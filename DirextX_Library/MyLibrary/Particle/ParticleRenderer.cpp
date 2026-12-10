#include "ParticleRenderer.h"
#include <algorithm>
#include <cstddef>
#include "../Billboard/Billboard.h"
#include "../VertexBuffer/VertexBuffer.h"
#include "../IndexBuffer/IndexBuffer.h"
#include "../RootSignature/RootSignature.h"
#include "../PipelineState/PipelineStateManager.h"
#include "../RenderTarget/SceneLayout.h"
#include "../ConstBuffer/ConstBuffer.h"
#include "../Camera3D/Camera3D.h"
#include "../Engine/Engine.h"

namespace
{
	const wchar_t* const VsPath = L"Shader/Particle/ParticleVertexShader.hlsl";
	const wchar_t* const PsPath = L"Shader/Particle/ParticlePixelShader.hlsl";

	bool Compile(const wchar_t* _path, const char* _entry, const char* _target, ComPtr<ID3D10Blob>& _out)
	{
		ComPtr<ID3D10Blob> error;
		HRESULT hr = S_OK;
		if (PipelineStateManager::GetInstance()->CompileShader(_path, _entry, _target, _out, error, hr))
		{
			return true;
		}
		OutputDebugStringW(L"ParticleRenderer: シェーダーのコンパイルに失敗\n");
		if (error)
		{
			OutputDebugStringA(static_cast<const char*>(error->GetBufferPointer()));
		}
		return false;
	}
}

ParticleRenderer::ParticleRenderer()
{
}

ParticleRenderer::~ParticleRenderer()
{
}

bool ParticleRenderer::Init(const Billboard& _billboard, UINT _capacity)
{
	inited = false;
	capacity = _capacity > 0 ? _capacity : 1;
	order.reserve(capacity);

	if (!_billboard.rootSignature || !_billboard.vertexBuffer || !_billboard.indexBuffer || !_billboard.descriptorHandle)
	{
		OutputDebugStringW(L"ParticleRenderer::Init: Billboard が Load されていません\n");
		return false;
	}

	for (int i = 0; i < BlendCount; ++i)
	{
		if (!CreatePipeline(_billboard.rootSignature->Get(), static_cast<BlendState>(i)))
		{
			return false;
		}
	}

	const UINT64 size = static_cast<UINT64>(capacity) * sizeof(InstanceData);
	const CD3DX12_HEAP_PROPERTIES heapProp(D3D12_HEAP_TYPE_UPLOAD);
	const CD3DX12_RESOURCE_DESC resourceDesc = CD3DX12_RESOURCE_DESC::Buffer(size);

	for (int i = 0; i < FRAME_BUFFER_COUNT; i++)
	{
		auto hr = Engine::GetInstance()->Device()->CreateCommittedResource(&heapProp, D3D12_HEAP_FLAG_NONE, &resourceDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(instanceBuffer[i].ReleaseAndGetAddressOf()));
		void* ptr = nullptr;
		if (FAILED(hr) || FAILED(instanceBuffer[i]->Map(0, nullptr, &ptr)))
		{
			OutputDebugStringW(L"ParticleRenderer: インスタンス用バッファの生成に失敗\n");
			return false;
		}

		mapped[i] = static_cast<InstanceData*>(ptr);
		instanceView[i].BufferLocation = instanceBuffer[i]->GetGPUVirtualAddress();
		instanceView[i].SizeInBytes = static_cast<UINT>(size);
		instanceView[i].StrideInBytes = static_cast<UINT>(sizeof(InstanceData));

		matrixBuffer[i] = std::make_unique<ConstBuffer>(sizeof(MatrixTransform));
		cameraBuffer[i] = std::make_unique<ConstBuffer>(sizeof(CameraParam));
		if (!matrixBuffer[i]->IsValid() || !cameraBuffer[i]->IsValid())
		{
			return false;
		}

	}
	inited = true;
    return inited;
}

void ParticleRenderer::Draw(const Billboard& _billboard, const std::vector<Particle>& _particles, BlendState _blend, int _sheetColumns, int _sheetRows)
{
	if (!inited || _particles.empty())
	{
		return;
	}

	const UINT frameIndex = Engine::GetInstance()->CurrentBackBufferIndex();
	auto* commandList = Engine::GetInstance()->CommandList();
	const Camera3D* camera = Camera3D::GetInstance();

	const size_t count = _particles.size() < capacity ? _particles.size() : static_cast<size_t>(capacity);

	// 通常の半透明は、奥の粒から描く(他の混ぜ方は順番がほぼ関係ない)
	order.clear();
	const Vector3 cameraPos = camera->GetPosition();
	const Vector3 forward = (camera->GetTarget() - cameraPos).Normalize();
	for (size_t i = 0; i < count; ++i)
	{
		order.emplace_back((_particles[i].position - cameraPos).Dot(forward), i);
	}
	if (_blend == BlendState::ALPHA)
	{
		std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
	}

	// コマ1つ分の UV と縦横比(Billboard の SetRect の範囲を分割する)
	const int columns = _sheetColumns > 1 ? _sheetColumns : 1;
	const int rows = _sheetRows > 1 ? _sheetRows : 1;
	const Vector4 rect = _billboard.uvRect;
	const float frameWidth = rect.z / columns;
	const float frameHeight = rect.w / rows;
	const float pixelWidth = frameWidth * _billboard.textureSize.width;
	const float pixelHeight = frameHeight * _billboard.textureSize.height;
	const float heightPerWidth = pixelWidth > 0.0f ? pixelHeight / pixelWidth : 1.0f;

	for (size_t i = 0; i < count; ++i)
	{
		const Particle& p = _particles[order[i].second];
		const int column = static_cast<int>(p.frame) % columns;
		const int row = (static_cast<int>(p.frame) / columns) % rows;

		InstanceData data;
		data.positionRotation = Vector4(p.position.x, p.position.y, p.position.z, p.rotation);
		data.size = Vector2(p.size, p.size * heightPerWidth);
		data.color = Vector4(p.color.x, p.color.y, p.color.z, p.color.w);
		data.uvRect = Vector4(rect.x + column * frameWidth, rect.y + row * frameHeight, frameWidth, frameHeight);
		mapped[frameIndex][i] = data;
	}

	auto* matrix = matrixBuffer[frameIndex]->GetPtr<MatrixTransform>();
	matrix->World = DirectX::XMMatrixIdentity();
	matrix->View = camera->GetViewMatrix();
	matrix->Proj = camera->GetProjectionMatrix();

	auto* param = cameraBuffer[frameIndex]->GetPtr<CameraParam>();
	const Vector3 up = camera->GetUpVec();
	param->position = Vector4(cameraPos.x, cameraPos.y, cameraPos.z, 1.0f);
	param->up = Vector4(up.x, up.y, up.z, 0.0f);
	param->bloomIntensity = bloomIntensity;
	param->yAxisOnly = _billboard.yBillBoard ? 1.0f : 0.0f;

	commandList->SetGraphicsRootSignature(_billboard.rootSignature->Get());
	commandList->SetPipelineState(pipelines[static_cast<int>(_blend)].Get());
	commandList->SetDescriptorHeaps(1, DescriptorHeap::GetInstance()->GetHeap().GetAddressOf());
	commandList->SetGraphicsRootConstantBufferView(0, matrixBuffer[frameIndex]->GetAddress());
	commandList->SetGraphicsRootDescriptorTable(1, _billboard.descriptorHandle->handleGPU);
	commandList->SetGraphicsRootConstantBufferView(3, cameraBuffer[frameIndex]->GetAddress());

	const D3D12_VERTEX_BUFFER_VIEW views[2] = { _billboard.vertexBuffer->GetView(), instanceView[frameIndex] };
	commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	commandList->IASetVertexBuffers(0, 2, views);
	commandList->IASetIndexBuffer(&_billboard.indexBuffer->View());
	commandList->DrawIndexedInstanced(6, static_cast<UINT>(count), 0, 0, 0);
}

bool ParticleRenderer::CreatePipeline(ID3D12RootSignature* _rootSignature, BlendState _blend)
{
	static const D3D12_INPUT_ELEMENT_DESC elements[] =
	{
		// スロット0 : Billboard の頂点(使うのは座標と UV だけ)
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(Vertex, position), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, offsetof(Vertex, uv),       D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		// スロット1 : 1粒ごと
		{ "IPOSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, offsetof(InstanceData, positionRotation), D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 },
		{ "ISIZE",     0, DXGI_FORMAT_R32G32_FLOAT,       1, offsetof(InstanceData, size),             D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 },
		{ "ICOLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, offsetof(InstanceData, color),            D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 },
		{ "IUVRECT",   0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, offsetof(InstanceData, uvRect),           D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 },
	};

	ComPtr<ID3D10Blob> vs;
	ComPtr<ID3D10Blob> ps;
	const char* psEntry = _blend == BlendState::MUL ? "ParticlePsMultiply" : "ParticlePsMain";
	if (!Compile(VsPath, "ParticleVsMain", "vs_5_0", vs) || !Compile(PsPath, psEntry, "ps_5_0", ps))
	{
		return false;
	}

	D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
	desc.pRootSignature = _rootSignature;
	desc.VS = CD3DX12_SHADER_BYTECODE(vs.Get());
	desc.PS = CD3DX12_SHADER_BYTECODE(ps.Get());
	desc.InputLayout = { elements, static_cast<UINT>(std::size(elements)) };
	desc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
	desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	desc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	desc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
	// 半透明の粒は、深度を比べるだけで書き込まない(粒どうしが四角く欠けないように)
	desc.DepthStencilState.DepthWriteMask = _blend == BlendState::NO_BLEND ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
	desc.SampleMask = UINT_MAX;
	desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	desc.NumRenderTargets = SceneLayout::Count;
	for (UINT i = 0; i < SceneLayout::Count; ++i)
	{
		desc.RTVFormats[i] = SceneLayout::Formats[i];
	}
	desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
	desc.SampleDesc.Count = 1;

	D3D12_RENDER_TARGET_BLEND_DESC color = desc.BlendState.RenderTarget[0];
	color.BlendEnable = _blend != BlendState::NO_BLEND;
	color.BlendOp = D3D12_BLEND_OP_ADD;
	color.SrcBlend = D3D12_BLEND_SRC_ALPHA;
	color.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
	color.SrcBlendAlpha = D3D12_BLEND_ONE;
	color.DestBlendAlpha = D3D12_BLEND_ZERO;
	color.BlendOpAlpha = D3D12_BLEND_OP_ADD;

	switch (_blend)
	{
	case BlendState::ADD:
		color.DestBlend = D3D12_BLEND_ONE;
		break;
	case BlendState::SUB:
		color.DestBlend = D3D12_BLEND_ONE;
		color.BlendOp = D3D12_BLEND_OP_REV_SUBTRACT; // 背景 - 粒
		break;
	case BlendState::MUL:
		color.SrcBlend = D3D12_BLEND_ZERO;
		color.DestBlend = D3D12_BLEND_SRC_COLOR;
		break;
	default:
		break;
	}

	desc.BlendState.IndependentBlendEnable = TRUE;
	desc.BlendState.RenderTarget[SceneLayout::Color] = color;

	// Bloom ターゲットも色と同じ混ぜ方にする。減算・乗算では変更しない
	D3D12_RENDER_TARGET_BLEND_DESC bloom = color;
	if (_blend == BlendState::SUB || _blend == BlendState::MUL)
	{
		bloom.BlendEnable = FALSE;
		bloom.RenderTargetWriteMask = 0;
	}
	desc.BlendState.RenderTarget[SceneLayout::Bloom] = bloom;

	// ルートシグネチャが共有のものなので、同じ設定の PSO は使い回される
	pipelines[static_cast<int>(_blend)] = PipelineStateManager::GetInstance()->GetOrCreate(desc);
	if (!pipelines[static_cast<int>(_blend)])
	{
		OutputDebugStringW(L"ParticleRenderer: パイプラインステートの生成に失敗\n");
		return false;
	}
	return true;
}
