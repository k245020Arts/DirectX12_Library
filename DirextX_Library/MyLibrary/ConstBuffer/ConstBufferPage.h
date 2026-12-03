#pragma once
#include "../../DirectX12_Library/d3dx12.h"
#include "../Comptr.h"
#include <mutex>
#include <unordered_map>
#include <vector>

class ConstBufferPage
{
public:
	explicit ConstBufferPage(UINT64 _capacity);
	~ConstBufferPage();

	bool IsValid() const { return isValid; }

	// _size バイトを切り出す。いっぱいなら false
	bool Allocate(UINT64 _size, UINT64& _outOffset);

	// 切り出したブロックを返す(同じサイズの要求に再利用される)
	void Free(UINT64 _offset, UINT64 _size);

	char* Mapped() const { return mapped; }
	D3D12_GPU_VIRTUAL_ADDRESS GpuBase() const { return gpuBase; }

private:
	ConstBufferPage(const ConstBufferPage&) = delete;
	void operator = (const ConstBufferPage&) = delete;

	bool isValid = false;
	ComPtr<ID3D12Resource> buffer;
	char* mapped = nullptr;
	D3D12_GPU_VIRTUAL_ADDRESS gpuBase = 0;

	std::mutex mutex;
	const UINT64 capacity; //このページの最大容量
	UINT64 used = 0; // ここまでは切り出し済み
	std::unordered_map<UINT64, std::vector<UINT64>> freeBlocks;
};
