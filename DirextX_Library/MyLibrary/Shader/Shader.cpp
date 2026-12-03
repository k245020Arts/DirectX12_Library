#include "Shader.h"
#include "../PipelineState/PipelineState.h"
#include "../DirectX12Imgui/DirectX12Imgui.h"
#include <d3dcompiler.h>
#include <d3d12shader.h>
#include <algorithm>
#include <cctype>

#pragma comment(lib, "d3dcompiler.lib")

namespace
{
	constexpr UINT kCustomRegister = 8; // カスタムシェーダー用の定数バッファのレジスタ番号（b8）

	std::wstring ToWide(const std::string& _s)
	{
		if (_s.empty())
		{
			return std::wstring();
		}
		const int length = MultiByteToWideChar(CP_UTF8, 0, _s.c_str(), static_cast<int>(_s.size()), nullptr, 0);
		std::wstring wide(length, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, _s.c_str(), static_cast<int>(_s.size()), &wide[0], length);
		return wide;
	}

	// シェーダーから読み取った b8 の cbuffer
	struct CBufferLayout
	{
		bool found = false;
		UINT size = 0;
		std::vector<ShaderVariable> vars;
		std::vector<uint8_t> defaults; // HLSL に初期値が書かれていれば、その値
	};

	// コンパイル済みシェーダーから、b8 の cbuffer の中身を読み取る（b8 がなければ found のまま false）
	void ReflectCBuffer8(ID3D10Blob* _blob, CBufferLayout& _out)
	{
		ComPtr<ID3D12ShaderReflection> reflection;
		if (FAILED(D3DReflect(_blob->GetBufferPointer(), _blob->GetBufferSize(), IID_PPV_ARGS(reflection.GetAddressOf()))))
		{
			OutputDebugStringW(L"Shader: シェーダーのリフレクションに失敗しました\n");
			return;
		}

		D3D12_SHADER_DESC shaderDesc = {};
		reflection->GetDesc(&shaderDesc);

		for (UINT i = 0; i < shaderDesc.BoundResources; i++)
		{
			D3D12_SHADER_INPUT_BIND_DESC bind = {};
			reflection->GetResourceBindingDesc(i, &bind);

			// b8 の cbuffer だけを見る（BasicShaderHeader.hlsli などが、他のレジスタの cbuffer も宣言しているため）
			if (bind.Type != D3D_SIT_CBUFFER || bind.BindPoint != kCustomRegister || bind.Space != 0)
			{
				continue;
			}

			ID3D12ShaderReflectionConstantBuffer* cb = reflection->GetConstantBufferByName(bind.Name);
			if (cb == nullptr)
			{
				continue;
			}

			D3D12_SHADER_BUFFER_DESC cbDesc = {};
			cb->GetDesc(&cbDesc);

			_out.found = true;
			_out.size = cbDesc.Size;
			_out.defaults.assign(cbDesc.Size, 0);

			for (UINT j = 0; j < cbDesc.Variables; j++)
			{
				ID3D12ShaderReflectionVariable* var = cb->GetVariableByIndex(j);
				D3D12_SHADER_VARIABLE_DESC varDesc = {};
				var->GetDesc(&varDesc);

				D3D12_SHADER_TYPE_DESC typeDesc = {};
				var->GetType()->GetDesc(&typeDesc);

				ShaderVariable variable;
				variable.name = varDesc.Name;
				variable.offset = varDesc.StartOffset;
				variable.size = varDesc.Size;
				variable.rows = typeDesc.Rows;
				variable.columns = typeDesc.Columns;
				variable.used = (varDesc.uFlags & D3D_SVF_USED) != 0;

				// 配列と構造体は、名前指定の対象外（SetRaw でだけ書ける）
				const bool plain = (typeDesc.Elements == 0) &&
					(typeDesc.Class == D3D_SVC_SCALAR || typeDesc.Class == D3D_SVC_VECTOR ||
						typeDesc.Class == D3D_SVC_MATRIX_ROWS || typeDesc.Class == D3D_SVC_MATRIX_COLUMNS);
				if (plain)
				{
					switch (typeDesc.Type)
					{
					case D3D_SVT_FLOAT: 
						variable.type = ShaderVarType::Float; 
						break;
					case D3D_SVT_INT:   
						variable.type = ShaderVarType::Int;   
						break;
					case D3D_SVT_UINT:  
						variable.type = ShaderVarType::UInt; 
						break;
					case D3D_SVT_BOOL:  
						variable.type = ShaderVarType::Bool; 
						break;
					default:
						break;
					}
				}

				// HLSL に初期値が書かれていれば、その値から始める
				if (varDesc.DefaultValue != nullptr && varDesc.StartOffset + varDesc.Size <= _out.defaults.size())
				{
					std::memcpy(_out.defaults.data() + varDesc.StartOffset, varDesc.DefaultValue, varDesc.Size);
				}

				_out.vars.push_back(std::move(variable));
			}
			return;
		}
	}

	bool SameLayout(const CBufferLayout& _a, const CBufferLayout& _b)
	{
		if (_a.size != _b.size || _a.vars.size() != _b.vars.size())
		{
			return false;
		}
		for (size_t i = 0; i < _a.vars.size(); i++)
		{
			if (_a.vars[i].name != _b.vars[i].name || _a.vars[i].offset != _b.vars[i].offset || _a.vars[i].size != _b.vars[i].size)
			{
				return false;
			}
		}
		return true;
	}

	// 名前に color / colour を含む、または col で終わるものは、色として扱う
	bool IsColorName(const std::string& _name)
	{
		std::string lower = _name;
		std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		if (lower.find("color") != std::string::npos || lower.find("colour") != std::string::npos)
		{
			return true;
		}
		return lower.size() >= 3 && lower.compare(lower.size() - 3, 3, "col") == 0;
	}
}

Shader::Shader(const ShaderDesc& _desc) : desc(_desc)
{
	Reflect();
}

std::shared_ptr<Shader> Shader::Create(const std::wstring& _psFilePath, const std::string& _psEntryPoint)
{
	ShaderDesc desc;
	desc.psFilePath = _psFilePath;
	desc.psEntryPoint = _psEntryPoint;
	return std::make_shared<Shader>(desc);
}

std::shared_ptr<Shader> Shader::Create(const std::wstring& _vsFilePath, const std::string& _vsEntryPoint,
	const std::wstring& _psFilePath, const std::string& _psEntryPoint)
{
	ShaderDesc desc;
	desc.vsFilePath = _vsFilePath;
	desc.vsEntryPoint = _vsEntryPoint;
	desc.psFilePath = _psFilePath;
	desc.psEntryPoint = _psEntryPoint;
	return std::make_shared<Shader>(desc);
}

std::shared_ptr<Shader> Shader::Create(const ShaderDesc& _desc)
{
	return std::make_shared<Shader>(_desc);
}

void Shader::Reflect()
{
	// PS をコンパイルする。結果はキャッシュされるので、形状に登録するときに二度コンパイルされることはない
	ComPtr<ID3D10Blob> psBlob;
	std::string error;
	if (desc.psFilePath.empty() || !PipelineState::CompileShader(desc.psFilePath, desc.psEntryPoint, "ps_5_0", psBlob, &error))
	{
		OutputDebugStringW((L"Shader: ピクセルシェーダーのコンパイルに失敗: " + desc.psFilePath + L"\n").c_str());
		if (!error.empty())
		{
			OutputDebugStringA(error.c_str());
		}
		return;
	}
	valid = true;

	CBufferLayout layout;
	ReflectCBuffer8(psBlob.Get(), layout);

	// VS を自分で指定したときは、VS 側の b8 も読む（頂点を動かすパラメーターなど）
	if (!desc.vsFilePath.empty())
	{
		ComPtr<ID3D10Blob> vsBlob;
		error.clear();
		if (PipelineState::CompileShader(desc.vsFilePath, desc.vsEntryPoint, "vs_5_0", vsBlob, &error))
		{
			CBufferLayout vsLayout;
			ReflectCBuffer8(vsBlob.Get(), vsLayout);

			if (vsLayout.found)
			{
				if (!layout.found)
				{
					layout = std::move(vsLayout);
				}
				else if (!SameLayout(layout, vsLayout))
				{
					// VS と PS は、同じ b8 を見る。定義がずれていると、片方で値が正しく読めない
					OutputDebugStringW(L"Shader: VS と PS で b8 の cbuffer の定義が違います。同じ定義をそろえてください\n");
					layout.size = (std::max)(layout.size, vsLayout.size);
					layout.defaults.resize(layout.size, 0);
				}
			}
		}
		else
		{
			OutputDebugStringW((L"Shader: 頂点シェーダーのコンパイルに失敗: " + desc.vsFilePath + L"\n").c_str());
			if (!error.empty())
			{
				OutputDebugStringA(error.c_str());
			}
		}
	}

	if (!layout.found)
	{
		return; // b8 を使わないシェーダー
	}

	if (!AllocateConstantBuffer(layout.size, layout.defaults.data(), layout.defaults.size()))
	{
		return;
	}

	variables = std::move(layout.vars);
	for (size_t i = 0; i < variables.size(); i++)
	{
		nameToIndex[variables[i].name] = i;
	}
}

bool Shader::AllocateConstantBuffer(size_t _size, const void* _initial, size_t _initialSize)
{
	const size_t size = (_size + 15) & ~static_cast<size_t>(15); // cbuffer は16バイト単位
	if (size == 0)
	{
		return false;
	}

	std::vector<std::shared_ptr<ConstBuffer>> buffers(FRAME_BUFFER_COUNT);
	for (auto& cb : buffers)
	{
		cb = std::make_shared<ConstBuffer>(size);
		if (!cb->IsValid())
		{
			OutputDebugStringW(L"Shader: 定数バッファの生成に失敗\n");
			return false;
		}

		std::memset(cb->GetPtr(), 0, size);
		if (_initial != nullptr)
		{
			std::memcpy(cb->GetPtr(), _initial, (std::min)(_initialSize, size));
		}
	}

	constant = std::move(buffers);
	constantSize = size;
	shadow.assign(size, 0);
	if (_initial != nullptr)
	{
		std::memcpy(shadow.data(), _initial, (std::min)(_initialSize, size));
	}
	return true;
}

void Shader::WriteBytes(UINT _offset, const void* _data, size_t _size)
{
	if (constant.empty() || _offset + _size > constantSize)
	{
		return;
	}

	std::memcpy(shadow.data() + _offset, _data, _size);
	for (auto& cb : constant)
	{
		std::memcpy(static_cast<uint8_t*>(cb->GetPtr()) + _offset, _data, _size);
	}
}

void Shader::WarnOnce(const std::string& _name, const wchar_t* _message) const
{
	// 同じ変数・同じ理由の警告は、1回だけ出す（毎フレーム呼ばれても、Output ウィンドウが埋まらないように）
	const std::string key = _name + "#" + std::to_string(reinterpret_cast<uintptr_t>(_message));
	if (!warned.insert(key).second)
	{
		return;
	}
	OutputDebugStringW((L"Shader: 変数 '" + ToWide(_name) + L"': " + _message + L"\n").c_str());
}

const ShaderVariable* Shader::Find(const std::string& _name) const
{
	auto it = nameToIndex.find(_name);
	if (it == nameToIndex.end())
	{
		WarnOnce(_name, constant.empty()
			? L"b8 の cbuffer がありません（HLSL に register(b8) の cbuffer を書いてください）"
			: L"b8 の cbuffer に、その名前の変数がありません");
		return nullptr;
	}
	return &variables[it->second];
}

bool Shader::SetNumeric(const std::string& _name, ShaderVarType _type, UINT _columns, const void* _data)
{
	const ShaderVariable* v = Find(_name);
	if (v == nullptr)
	{
		return false;
	}
	if (v->type != _type || v->rows != 1 || v->columns != _columns)
	{
		WarnOnce(_name, L"型が合いません（HLSL の宣言と、呼んだ関数が違います）");
		return false;
	}
	WriteBytes(v->offset, _data, static_cast<size_t>(_columns) * 4);
	return true;
}

bool Shader::GetNumeric(const std::string& _name, ShaderVarType _type, UINT _columns, void* _out) const
{
	const ShaderVariable* v = Find(_name);
	if (v == nullptr)
	{
		return false;
	}
	if (v->type != _type || v->rows != 1 || v->columns != _columns || v->offset + _columns * 4 > shadow.size())
	{
		WarnOnce(_name, L"型が合いません（HLSL の宣言と、呼んだ関数が違います）");
		return false;
	}
	std::memcpy(_out, shadow.data() + v->offset, static_cast<size_t>(_columns) * 4);
	return true;
}

bool Shader::SetFloat(const std::string& _name, float _v)
{
	return SetNumeric(_name, ShaderVarType::Float, 1, &_v);
}

bool Shader::SetFloat2(const std::string& _name, float _x, float _y)
{
	const float v[2] = { _x, _y };
	return SetNumeric(_name, ShaderVarType::Float, 2, v);
}

bool Shader::SetFloat3(const std::string& _name, float _x, float _y, float _z)
{
	const float v[3] = { _x, _y, _z };
	return SetNumeric(_name, ShaderVarType::Float, 3, v);
}

bool Shader::SetFloat4(const std::string& _name, float _x, float _y, float _z, float _w)
{
	const float v[4] = { _x, _y, _z, _w };
	return SetNumeric(_name, ShaderVarType::Float, 4, v);
}

bool Shader::SetInt(const std::string& _name, int _v)
{
	return SetNumeric(_name, ShaderVarType::Int, 1, &_v);
}

bool Shader::SetUInt(const std::string& _name, unsigned int _v)
{
	return SetNumeric(_name, ShaderVarType::UInt, 1, &_v);
}

bool Shader::SetBool(const std::string& _name, bool _v)
{
	const int v = _v ? 1 : 0; // HLSL の bool は、cbuffer の中では4バイト
	return SetNumeric(_name, ShaderVarType::Bool, 1, &v);
}

bool Shader::SetRaw(const std::string& _name, const void* _data, size_t _size)
{
	const ShaderVariable* v = Find(_name);
	if (v == nullptr)
	{
		return false;
	}
	if (_size > v->size)
	{
		WarnOnce(_name, L"SetRaw: 渡されたサイズが、変数より大きいです");
		return false;
	}
	WriteBytes(v->offset, _data, _size);
	return true;
}

bool Shader::GetFloat(const std::string& _name, float& _out) const
{
	return GetNumeric(_name, ShaderVarType::Float, 1, &_out);
}

bool Shader::GetFloats(const std::string& _name, float* _out, UINT _count) const
{
	if (_count < 1 || _count > 4)
	{
		return false;
	}
	return GetNumeric(_name, ShaderVarType::Float, _count, _out);
}

bool Shader::GetInt(const std::string& _name, int& _out) const
{
	return GetNumeric(_name, ShaderVarType::Int, 1, &_out);
}

bool Shader::GetBool(const std::string& _name, bool& _out) const
{
	int v = 0;
	if (!GetNumeric(_name, ShaderVarType::Bool, 1, &v))
	{
		return false;
	}
	_out = (v != 0);
	return true;
}

void Shader::SetRange(const std::string& _name, float _min, float _max)
{
	const auto it = nameToIndex.find(_name);
	if (it == nameToIndex.end())
	{
		WarnOnce(_name, L"SetRange: その名前の変数がありません");
		return;
	}
	ShaderVariable& v = variables[it->second];
	v.hasRange = true;
	v.rangeMin = _min;
	v.rangeMax = _max;
}

void Shader::DrawImgui(const char* _label)
{
	ImGui::PushID(this);

	if (_label != nullptr)
	{
		ImGui::TextUnformatted(_label);
		ImGui::Separator();
	}

	if (!valid)
	{
		ImGui::TextDisabled(u8"シェーダーのコンパイルに失敗しています");
	}
	else if (variables.empty())
	{
		ImGui::TextDisabled(u8"b8 のパラメーターがありません");
	}

	for (size_t i = 0; i < variables.size(); i++)
	{
		const ShaderVariable& v = variables[i];
		if (!v.used)
		{
			continue; // シェーダーの中で使っていない変数は、いじっても意味がない
		}

		ImGui::PushID(static_cast<int>(i));
		const char* label = v.name.c_str();
		const uint8_t* current = shadow.data() + v.offset;
		bool changed = false;

		const bool editable = (v.rows == 1) && (v.columns >= 1 && v.columns <= 4) &&
			(v.offset + v.columns * 4 <= shadow.size());

		if (!editable || v.type == ShaderVarType::Unsupported)
		{
			ImGui::TextDisabled(u8"%s （この型は未対応。SetRaw で書けます）", label);
		}
		else if (v.type == ShaderVarType::Float)
		{
			float f[4] = {};
			std::memcpy(f, current, static_cast<size_t>(v.columns) * 4);

			if (v.columns == 1)
			{
				changed = v.hasRange ? ImGui::SliderFloat(label, f, v.rangeMin, v.rangeMax) : ImGui::DragFloat(label, f, 0.01f);
			}
			else if (v.columns == 2)
			{
				changed = v.hasRange ? ImGui::SliderFloat2(label, f, v.rangeMin, v.rangeMax) : ImGui::DragFloat2(label, f, 0.01f);
			}
			else if (v.columns == 3)
			{
				if (IsColorName(v.name)) 
				{ 
					changed = ImGui::ColorEdit3(label, f);
				}
				else { 
					changed = v.hasRange ? ImGui::SliderFloat3(label, f, v.rangeMin, v.rangeMax) : ImGui::DragFloat3(label, f, 0.01f); 
				}
			}
			else
			{
				if (IsColorName(v.name)) 
				{ 
					changed = ImGui::ColorEdit4(label, f);
				}
				else { 
					changed = v.hasRange ? ImGui::SliderFloat4(label, f, v.rangeMin, v.rangeMax) : ImGui::DragFloat4(label, f, 0.01f); 
				}
			}

			if (changed)
			{
				WriteBytes(v.offset, f, static_cast<size_t>(v.columns) * 4);
			}
		}
		else if (v.type == ShaderVarType::Int || v.type == ShaderVarType::UInt)
		{
			int n[4] = {};
			std::memcpy(n, current, static_cast<size_t>(v.columns) * 4);
			const bool isUnsigned = (v.type == ShaderVarType::UInt);
			const int minValue = v.hasRange ? static_cast<int>(v.rangeMin) : (isUnsigned ? 0 : -100000);
			const int maxValue = v.hasRange ? static_cast<int>(v.rangeMax) : 100000;

			if (v.columns == 1)
			{
				changed = v.hasRange ? ImGui::SliderInt(label, n, minValue, maxValue) : ImGui::DragInt(label, n, 1.0f);
			}
			else if (v.columns == 2) 
			{ 
				changed = ImGui::DragInt2(label, n); 
			}
			else if (v.columns == 3) 
			{ 
				changed = ImGui::DragInt3(label, n); 
			}
			else 
			{ 
				changed = ImGui::DragInt4(label, n);
			}

			if (changed)
			{
				if (isUnsigned)
				{
					for (UINT k = 0; k < v.columns; k++) 
					{
						n[k] = (std::max)(n[k], 0); 
					}
				}
				WriteBytes(v.offset, n, static_cast<size_t>(v.columns) * 4);
			}
		}
		else // Bool
		{
			int b[4] = {};
			std::memcpy(b, current, static_cast<size_t>(v.columns) * 4);

			for (UINT k = 0; k < v.columns; k++)
			{
				bool on = (b[k] != 0);
				ImGui::PushID(static_cast<int>(k));
				if (ImGui::Checkbox(v.columns == 1 ? label : "##bool", &on))
				{
					b[k] = on ? 1 : 0;
					changed = true;
				}
				ImGui::PopID();
				if (k + 1 < v.columns)
				{ 
					ImGui::SameLine(); 
				}
			}
			if (v.columns > 1)
			{ 
				ImGui::SameLine(); ImGui::TextUnformatted(label);
			}

			if (changed)
			{
				WriteBytes(v.offset, b, static_cast<size_t>(v.columns) * 4);
			}
		}

		ImGui::PopID();
	}

	ImGui::PopID();
}

// ---------------------------------------------------------------------------

ShaderSupport::ShaderSupport() = default;
ShaderSupport::~ShaderSupport() = default;

bool ShaderSupport::SetShader(std::shared_ptr<Shader> _shader)
{
	if (_shader == nullptr)
	{
		ClearShader();
		return true;
	}

	const ShaderDesc& desc = _shader->GetDesc();
	if (desc.psFilePath.empty())
	{
		OutputDebugStringW(L"SetShader: ピクセルシェーダーのファイルパスが空です\n");
		return false;
	}

	// ルートシグネチャは Load / 初期化のときに作られる。それより前だと空
	const ShaderPipelineParams params = GetShaderPipelineParams();
	if (params.rootSignature == nullptr)
	{
		OutputDebugStringW(L"SetShader: ルートシグネチャが未作成です（Load の後に呼ぶ）か、この形状は Shader に未対応です\n");
		return false;
	}

	// 通常のシェーダーと同じ設定（入力レイアウト・描画先）で、シェーダーだけ差し替えたパイプラインを作る
	auto newPipeline = std::make_unique<PipelineState>(params.topologyType);
	newPipeline->SetInputLayout(params.inputLayout);
	newPipeline->SetRootSignature(params.rootSignature);
	newPipeline->SetDrawLayOut(params.fillMode);

	if (desc.vsFilePath.empty())
	{
		newPipeline->SetVS(params.defaultVsPath, params.defaultVsEntry);
	}
	else
	{
		newPipeline->SetVS(desc.vsFilePath, desc.vsEntryPoint);
	}
	newPipeline->SetPS(desc.psFilePath, desc.psEntryPoint);

	if (params.renderTargetFormats != nullptr)
	{
		newPipeline->SetRenderTargetFormats(params.renderTargetFormats, params.renderTargetCount);
		newPipeline->SetExtraTargetOutput(params.extraTargetOutput);
	}
	newPipeline->Create();

	// PS が空でも D3D12 は PSO を作れてしまう（何も描かれなくなる）ので、コンパイルの成否も見る
	if (!newPipeline->IsSuccess() || !newPipeline->ShadersCompiled())
	{
		OutputDebugStringW((L"SetShader: パイプラインの生成に失敗しました: " + desc.psFilePath + L"\n").c_str());
		return false; // 今の設定は変えない
	}

	newPipeline->SetBlendMode(shaderBlend);

	shader = std::move(_shader);
	shaderPipeline = std::move(newPipeline);
	shaderConstantRootIndex = params.constantRootIndex;
	return true;
}

void ShaderSupport::ClearShader()
{
	shaderEnabled = false;
	shaderPipeline.reset();
	shader.reset();
}

bool ShaderSupport::EnableShader(bool _enable)
{
	if (_enable && !HasShader())
	{
		OutputDebugStringW(L"EnableShader: Shader が登録されていません（SetShader を先に呼んでください）\n");
		shaderEnabled = false;
		return false;
	}

	shaderEnabled = _enable;
	return true;
}

bool ShaderSupport::IsShaderEnabled() const
{
	return shaderEnabled && shaderPipeline != nullptr && shader != nullptr && shader->IsEnabled();
}

PipelineState* ShaderSupport::GetActiveShaderPipeline() const
{
	return IsShaderEnabled() ? shaderPipeline.get() : nullptr;
}

ID3D12PipelineState* ShaderSupport::ResolveShaderPipeline(PipelineState* _normal) const
{
	if (IsShaderEnabled())
	{
		return shaderPipeline->GetPipelineState();
	}
	return _normal->GetPipelineState();
}

void ShaderSupport::BindShaderConstants(ID3D12GraphicsCommandList* _commandList, UINT _frameIndex) const
{
	if (!IsShaderEnabled() || !shader->HasConstantBuffer())
	{
		return;
	}

	const D3D12_GPU_VIRTUAL_ADDRESS address = shader->GetConstantAddress(_frameIndex);
	if (address == 0)
	{
		return;
	}
	_commandList->SetGraphicsRootConstantBufferView(shaderConstantRootIndex, address);
}

void ShaderSupport::ApplyShaderBlendMode(BlendState _state)
{
	shaderBlend = _state;
	if (shaderPipeline)
	{
		shaderPipeline->SetBlendMode(_state);
	}
}
