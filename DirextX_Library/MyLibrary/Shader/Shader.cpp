#include "Shader.h"
#include "../PipelineState/PipelineState.h"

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
		OutputDebugStringW(L"SetShader: ルートシグネチャが未作成です（Load の後に呼んでください）\n");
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
