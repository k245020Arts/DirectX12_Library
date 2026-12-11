#include "ScreenCracks.h"
#include "../../Engine/Engine.h"
#include "../../RootSignature/RootSignature.h"
#include "../../PipelineState/PipelineState.h"
#include "../../DescriptorHeap/DescriptorHeap.h"
#include "../../ConstBuffer/ConstBuffer.h"
#include "../../Camera3D/Camera3D.h"

ScreenCracks::ScreenCracks()
{
}

ScreenCracks::~ScreenCracks()
{
}


bool ScreenCracks::Init()
{
    if (!param.Create())
    {
        return false;
    }

    rootSignature = std::make_unique<RootSignature>();

    rootSignature->SetPostEffectTwoInputRootSignature();

    pipelineState = std::make_unique<PipelineState>(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE);

    pipelineState->SetInputLayout(D3D12_INPUT_LAYOUT_DESC());
    pipelineState->SetRootSignature(rootSignature->Get());
    pipelineState->SetDepthEnable(false);
    pipelineState->SetDrawLayOut(D3D12_FILL_MODE_SOLID);
    pipelineState->SetVS(L"Shader/PostEffectBaseShader/PostEffectBaseVertexShader.hlsl", "PostEffectBaseVSShader");
    pipelineState->SetPS(L"Shader/PostEffectBaseShader/ScreenCracks/ScreenCracksPixelShader.hlsl", "PSMain");
    pipelineState->Create();

    if (!pipelineState->IsSuccess())
    {
        OutputDebugStringW(L"MosionBlur : パイプラインステートの生成に失敗\n");
        return false;
    }

    return true;
}

void ScreenCracks::Draw()
{
    
    DrawScreenCracks();
    
}

std::vector<PostEffectPassInfo> ScreenCracks::CreatePasses()
{
    // 1パスで完結する最終出力パスのみ
    return { { [this]() { DrawScreenCracks(); }, nullptr } };
}

void ScreenCracks::Reset()
{
    auto& p = param.Edit();
    p.progress = 0.0f;
    p.breakProgress = 0.0f;
    holdTimer = 0.0f;
}

void ScreenCracks::DrawScreenCracks()
{
    if (sceneTextures == nullptr)
    {
        return;
    }

    // カメラは動くので、ワールド座標を求めるための行列とカメラ位置を毎フレーム反映する
    auto camera = Camera3D::GetInstance();

    auto& p = param.Edit();

    if (IsEnabled())
    {
        const float holdTime = 0.25f;  // ひびが入りきった状態で止める秒数
        const float breakTime = 1.2f;  // 崩れ落ちるのにかける秒数
        const float dt = DeltaTime::GetInstance()->GetDeltaTimeMulTimeScale();

        // ひびが入る → ② 少し止まる → ③ 崩れ落ちる
        if (p.progress < 1.0f) {
            p.progress += dt;
            if (p.progress > 1.0f) {
                p.progress = 1.0f;
            }
        }
        else if (holdTimer < holdTime) {
            holdTimer += dt;
        }
        else if (p.breakProgress < 1.0f) {
            p.breakProgress += dt / breakTime;
            if (p.breakProgress > 1.0f) {
                p.breakProgress = 1.0f;
            }
        }
    }
    p.crackWidth = 0.03f;
    //p.progress = 0.03f;
    p.scale = 15.0f;
    p.refraction = 0.05f;

    auto commandList = Engine::GetInstance()->CommandList();

    auto heap = DescriptorHeap::GetInstance()->GetHeap();

    ID3D12DescriptorHeap* heaps[] =
    {
        heap.Get()
    };

    commandList->SetDescriptorHeaps(1, heaps);

    commandList->SetGraphicsRootSignature(rootSignature->Get());

    commandList->SetPipelineState(pipelineState->GetPipelineState());

    commandList->SetGraphicsRootDescriptorTable(0, inputTexture->handleGPU);
    commandList->SetGraphicsRootConstantBufferView(2, param.GetBuffer()->GetAddress());

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    commandList->DrawInstanced(3, 1, 0, 0);
}

