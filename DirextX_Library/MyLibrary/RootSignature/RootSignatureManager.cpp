#include "RootSignatureManager.h"
#include "../Engine/Engine.h"

HRESULT RootSignatureManager::GetOrCreate(ID3DBlob* _blob, ComPtr<ID3D12RootSignature>& _out)
{
	if (_blob == nullptr)
	{
		return E_INVALIDARG;
	}

	const std::string key(static_cast<const char*>(_blob->GetBufferPointer()), _blob->GetBufferSize());
	{
		std::lock_guard<std::mutex> lock(mutex);
		auto it = cache.find(key);
		if (it != cache.end())
		{
			_out = it->second;
			return S_OK;
		}
	}

	// 時間のかかる生成はロックの外で行う
	ComPtr<ID3D12RootSignature> rootSignature;
	const HRESULT hr = Engine::GetInstance()->Device()->CreateRootSignature(
		0, // GPUが複数ある場合のノードマスク（今回は1個しか無い想定なので0）
		_blob->GetBufferPointer(),
		_blob->GetBufferSize(),
		IID_PPV_ARGS(rootSignature.GetAddressOf()));

	if (FAILED(hr))
	{
		return hr;
	}

	std::lock_guard<std::mutex> lock(mutex);
	auto result = cache.emplace(key, rootSignature); // 同時に作られていたら、先に入った方を使う
	managedSet.insert(result.first->second.Get());
	_out = result.first->second;
	return S_OK;
}

bool RootSignatureManager::IsShared(const ID3D12RootSignature* _rootSignature) const
{
	if (_rootSignature == nullptr)
	{
		return false;
	}

	std::lock_guard<std::mutex> lock(mutex);
	return managedSet.count(_rootSignature) != 0;
}

void RootSignatureManager::Clear()
{
	std::lock_guard<std::mutex> lock(mutex);
	managedSet.clear();
	cache.clear();
}
