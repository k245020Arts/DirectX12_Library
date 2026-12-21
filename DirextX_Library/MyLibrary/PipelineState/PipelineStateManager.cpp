#include "PipelineStateManager.h"
#include "../Engine/Engine.h"
#include "../RootSignature/RootSignatureManager.h"
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <type_traits>

#pragma comment(lib, "d3dcompiler.lib")

namespace
{
#ifdef _DEBUG
	constexpr UINT shaderCompileFlags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#else
	constexpr UINT shaderCompileFlags = D3DCOMPILE_OPTIMIZATION_LEVEL3;
#endif

	// コンパイル結果を保存するフォルダ(いつ消しても次の起動で作り直される)
	const wchar_t* const shaderCacheDir = L"ShaderCache";

	// ---- PSO のキー作り(状態は持たない関数だけ) ----
	template<typename T>
	void Append(std::string& _key, const T& _value)
	{
		//memory_copyが出来ない値はコンパイル時にはじく
		static_assert(std::is_trivially_copyable<T>::value, "Appendは単純な値だけに使う");
		_key.append((const char*)&_value, sizeof(T));
	}

	uint64_t HashBytes(const void* _data, size_t _size)
	{
		const uint8_t * p = static_cast<const uint8_t*>(_data);
		uint64_t h = 14695981039346656037ull;
		for (size_t i = 0; i < _size; ++i)
		{
			h ^= p[i];
			h *= 1099511628211ull;
		}
		return h;
	}

	// include を展開したソースと、コンパイル条件から保存先を決める
	// (.hlsl / .hlsli のどちらを書き換えてもファイル名が変わる)
	// 前処理に失敗したときは空を返し、キャッシュを使わず普通にコンパイルする
	std::filesystem::path MakeShaderCachePath(const std::wstring& _path, const std::string& _entry, const char* _target)
	{
		const std::filesystem::path sourcePath(_path);
		std::ifstream file(sourcePath, std::ios::binary);
		if (!file)
		{
			return {};
		}
		const std::string source((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

		ComPtr<ID3DBlob> expanded;
		ComPtr<ID3DBlob> error;
		if (FAILED(D3DPreprocess(source.data(), source.size(), sourcePath.string().c_str(), nullptr,
			D3D_COMPILE_STANDARD_FILE_INCLUDE, expanded.GetAddressOf(), error.GetAddressOf())))
		{
			return {};
		}

		std::string key(static_cast<const char*>(expanded->GetBufferPointer()), expanded->GetBufferSize());
		key.push_back('\0');
		key += _entry;
		key.push_back('\0');
		key += _target;
		Append(key, shaderCompileFlags);
		Append(key, static_cast<UINT>(D3D_COMPILER_VERSION));

		char hash[17] = {};
		snprintf(hash, sizeof(hash), "%016llx", static_cast<unsigned long long>(HashBytes(key.data(), key.size())));

		std::wstring name = sourcePath.stem().wstring() + L"_";
		name.append(_entry.begin(), _entry.end());
		name += L"_";
		name.append(_target, _target + std::strlen(_target));
		name += L"_";
		name.append(hash, hash + 16);
		name += L".cso";

		return std::filesystem::path(shaderCacheDir) / name;
	}

	// 書きかけのファイルが残らないように、一時ファイルに書いてから名前を変える
	// 保存に失敗しても、次の起動でもう一度コンパイルするだけ
	void SaveShaderCache(ID3DBlob* _blob, const std::filesystem::path& _cachePath)
	{
		std::error_code ec;
		std::filesystem::create_directories(_cachePath.parent_path(), ec);

		std::filesystem::path tempPath = _cachePath;
		tempPath += L"." + std::to_wstring(GetCurrentThreadId()) + L".tmp";

		if (FAILED(D3DWriteBlobToFile(_blob, tempPath.c_str(), TRUE)))
		{
			OutputDebugStringW(L"ShaderCache: 保存に失敗\n");
			return;
		}
		std::filesystem::rename(tempPath, _cachePath, ec);
		if (ec)
		{
			std::filesystem::remove(tempPath, ec);
		}
	}

	void AppendShader(std::string& _key, const D3D12_SHADER_BYTECODE& _s)
	{
		 Append(_key, static_cast<uint64_t>(_s.BytecodeLength));
		 Append(_key, _s.BytecodeLength ? HashBytes(_s.pShaderBytecode, _s.BytecodeLength) : 0ull);
	}
	 
	// 構造体のパディングに入るゴミで一致しなくならないよう、メンバーを1つずつ追加する
	void AppendRenderTargetBlend(std::string & _key, const D3D12_RENDER_TARGET_BLEND_DESC & _b)
	{
		 Append(_key, _b.BlendEnable);
		 Append(_key, _b.LogicOpEnable);
		 Append(_key, _b.SrcBlend);
		 Append(_key, _b.DestBlend);
		 Append(_key, _b.BlendOp);
		 Append(_key, _b.SrcBlendAlpha);
		 Append(_key, _b.DestBlendAlpha);
		 Append(_key, _b.BlendOpAlpha);
		 Append(_key, _b.LogicOp);
		 Append(_key, _b.RenderTargetWriteMask);
	}
	 
	void AppendStencilOp(std::string & _key, const D3D12_DEPTH_STENCILOP_DESC & _o)
	{
		 Append(_key, _o.StencilFailOp);
		 Append(_key, _o.StencilDepthFailOp);
		 Append(_key, _o.StencilPassOp);
		 Append(_key, _o.StencilFunc);
	}
	 
	std::string BuildPsoKey(const D3D12_GRAPHICS_PIPELINE_STATE_DESC & _d)
	{
		 std::string key;
		 key.reserve(512);
		 
		Append(key, reinterpret_cast<uintptr_t>(_d.pRootSignature));
		AppendShader(key, _d.VS);
		AppendShader(key, _d.PS);
		 
			 	// ブレンド
		Append(key, _d.BlendState.AlphaToCoverageEnable);
		Append(key, _d.BlendState.IndependentBlendEnable);
		for (const auto& rt : _d.BlendState.RenderTarget)
		{
			AppendRenderTargetBlend(key, rt);
		}
		 
		Append(key, _d.SampleMask);
		 
		// ラスタライザー
		const D3D12_RASTERIZER_DESC & r = _d.RasterizerState;
		Append(key, r.FillMode);
		Append(key, r.CullMode);
		Append(key, r.FrontCounterClockwise);
		Append(key, r.DepthBias);
		Append(key, r.DepthBiasClamp);
		Append(key, r.SlopeScaledDepthBias);
		Append(key, r.DepthClipEnable);
		Append(key, r.MultisampleEnable);
		Append(key, r.AntialiasedLineEnable);
		Append(key, r.ForcedSampleCount);
		Append(key, r.ConservativeRaster);
		 
		// 深度・ステンシル
		const D3D12_DEPTH_STENCIL_DESC & ds = _d.DepthStencilState;
		Append(key, ds.DepthEnable);
		Append(key, ds.DepthWriteMask);
		Append(key, ds.DepthFunc);
		Append(key, ds.StencilEnable);
		Append(key, ds.StencilReadMask);
		Append(key, ds.StencilWriteMask);
		AppendStencilOp(key, ds.FrontFace);
		AppendStencilOp(key, ds.BackFace);
		 
		// 入力レイアウト(セマンティクス名は文字列の中身で比べる)
		Append(key, _d.InputLayout.NumElements);
		for (UINT i = 0; i < _d.InputLayout.NumElements; ++i)
		{
			const D3D12_INPUT_ELEMENT_DESC & e = _d.InputLayout.pInputElementDescs[i];
			key.append(e.SemanticName ? e.SemanticName : "");
			key.push_back('\0');
			Append(key, e.SemanticIndex);
			Append(key, e.Format);
			Append(key, e.InputSlot);
			Append(key, e.AlignedByteOffset);
			Append(key, e.InputSlotClass);
			Append(key, e.InstanceDataStepRate);
		}
		 
		Append(key, _d.IBStripCutValue);
		Append(key, _d.PrimitiveTopologyType);
		Append(key, _d.NumRenderTargets);
		for (const auto& f : _d.RTVFormats)
		{
			Append(key, f);
		}
		 Append(key, _d.DSVFormat);
		 Append(key, _d.SampleDesc.Count);
		 Append(key, _d.SampleDesc.Quality);
		 Append(key, _d.NodeMask);
		 Append(key, _d.Flags);
		 
		return key;
	}
	 
	
}

bool PipelineStateManager::CompileShader(const std::wstring& _path, const std::string& _entry, const char* _target, ComPtr<ID3D10Blob>& _outBlob, ComPtr<ID3D10Blob>& _errorBlob, HRESULT& _outHr)
{
	std::wstring key = _path;
	key += L'|';
	key.append(_entry.begin(), _entry.end());
	key += L'|';
	key.append(_target, _target + std::strlen(_target));
	{
		std::lock_guard<std::mutex> lock(shaderMutex);
		auto it = shaderCache.find(key);
		if (it != shaderCache.end())
		{
			_outBlob = it->second;
			_outHr = S_OK;
			return true;
		}
	}

	ComPtr<ID3DBlob> blob;
	const std::filesystem::path cachePath = MakeShaderCachePath(_path, _entry, _target);

	// 保存済みがあれば読み込むだけ
	if (!cachePath.empty() && SUCCEEDED(D3DReadFileToBlob(cachePath.c_str(), blob.GetAddressOf())))
	{
		_errorBlob.Reset();
		_outHr = S_OK;
	}
	else
	{
		OutputDebugStringW((L"ShaderCache: コンパイルします " + key + L"\n").c_str());

		_outHr = D3DCompileFromFile(_path.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, _entry.c_str(), _target, shaderCompileFlags, 0, blob.ReleaseAndGetAddressOf(), _errorBlob.ReleaseAndGetAddressOf());

		if (FAILED(_outHr))
		{
			_outBlob.Reset();
			return false; // 失敗はキャッシュしない
		}
		if (!cachePath.empty())
		{
			SaveShaderCache(blob.Get(), cachePath);
		}
	}
	{
		std::lock_guard<std::mutex> lock(shaderMutex);
		auto result = shaderCache.emplace(key, blob); // 同時に入った場合は、先に入った方を使う
		_outBlob = result.first->second;
	}
	return true;
}

ComPtr<ID3D12PipelineState> PipelineStateManager::GetOrCreate(const D3D12_GRAPHICS_PIPELINE_STATE_DESC& _desc)
{
	// 共有ルートシグネチャを使っていないもの(2D・ポストエフェクトなど)は、従来どおり毎回作る
	// (モデルごとに別のルートシグネチャを持つものまでキャッシュすると、増える一方になるため)
	// GS/HS/DS・ストリーム出力・キャッシュ済みPSOを使うものもキーに含めていないので対象外
	const bool cacheable = RootSignatureManager::GetInstance()->IsShared(_desc.pRootSignature) &&
		_desc.GS.BytecodeLength == 0 &&
		_desc.HS.BytecodeLength == 0 &&
		_desc.DS.BytecodeLength == 0 &&
		_desc.StreamOutput.NumEntries == 0 &&
		_desc.CachedPSO.CachedBlobSizeInBytes == 0;

	std::string key;
	if (cacheable)
	{
		key = BuildPsoKey(_desc);

		std::lock_guard<std::mutex> lock(psoMutex);
		auto it = psoCache.find(key);
		if (it != psoCache.end())
		{
			return it->second.pso;
		}
	}

	// 時間のかかる生成はロックの外で行う
	ComPtr<ID3D12PipelineState> pso;
	const HRESULT hr = Engine::GetInstance()->Device()->CreateGraphicsPipelineState(&_desc, IID_PPV_ARGS(pso.GetAddressOf()));
	if (FAILED(hr))
	{
		return nullptr;
	}

	if (cacheable)
	{
		PSOCacheEntry entry;
		entry.pso = pso;
		entry.rootSignature = _desc.pRootSignature;

		std::lock_guard<std::mutex> lock(psoMutex);
		auto result = psoCache.emplace(std::move(key), std::move(entry)); // 同時に作られていたら、先に入った方を使う
		return result.first->second.pso;
	}

	return pso;
}

void PipelineStateManager::Clear()
{
	{
		std::lock_guard<std::mutex> lock(psoMutex);
		psoCache.clear();
	}
	{
		std::lock_guard<std::mutex> lock(shaderMutex);
		shaderCache.clear();
	}
}
