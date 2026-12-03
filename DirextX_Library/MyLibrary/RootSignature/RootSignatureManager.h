#pragma once
#include "../Comptr.h"
#include "../SingleTon/SingletonBase.h"
#include "../../DirectX12_Library/d3dx12.h"
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>

class RootSignatureManager : public SingletonBase<RootSignatureManager>
{
public:
	// シリアライズ済みのルートシグネチャから実体を取得する。
	// 同じ中身のものがすでにあればそれを返し、なければ作って登録する
	HRESULT GetOrCreate(ID3DBlob* _blob, ComPtr<ID3D12RootSignature>& _out);

	// このクラスが管理しているルートシグネチャか
	bool IsShared(const ID3D12RootSignature* _rootSignature) const;

	// 管理しているものをすべて破棄する。デバイスを解放する前に呼ぶこと
	void Clear();

private:
	RootSignatureManager() = default;

	mutable std::mutex mutex;
	std::unordered_map<std::string, ComPtr<ID3D12RootSignature>> cache;
	std::unordered_set<const ID3D12RootSignature*> managedSet;

	friend class SingletonBase<RootSignatureManager>;
};
