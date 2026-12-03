#pragma once
#include "../Comptr.h"
#include "../SingleTon/SingletonBase.h"
#include "../../DirectX12_Library/d3dx12.h"
#include <d3dcompiler.h>
#include <mutex>
#include <string>
#include <unordered_map>

class PipelineStateManager : public SingletonBase<PipelineStateManager>
{
public:
	// シェーダーをコンパイルする。結果はキャッシュされる。
	// 失敗したときは false を返し、_outHr に HRESULT、_errorBlob に HLSL のエラー内容が入る
	bool CompileShader(const std::wstring& _path, const std::string& _entry, const char* _target, ComPtr<ID3D10Blob>& _outBlob, ComPtr<ID3D10Blob>& _errorBlob, HRESULT& _outHr);

	// CreateGraphicsPipelineState の代わりに使う。失敗したら nullptr
	ComPtr<ID3D12PipelineState> GetOrCreate(const D3D12_GRAPHICS_PIPELINE_STATE_DESC& _desc);

	// シェーダーと PSO のキャッシュをすべて破棄する。デバイスを解放する前に呼ぶこと
	void Clear();

private:
	PipelineStateManager() = default;

	struct PSOCacheEntry
	{
		ComPtr<ID3D12PipelineState> pso;
		ComPtr<ID3D12RootSignature> rootSignature;
	};

	std::mutex shaderMutex;
	std::unordered_map<std::wstring, ComPtr<ID3D10Blob>> shaderCache;

	std::mutex psoMutex;
	std::unordered_map<std::string, PSOCacheEntry> psoCache;

	friend class SingletonBase<PipelineStateManager>;
};
