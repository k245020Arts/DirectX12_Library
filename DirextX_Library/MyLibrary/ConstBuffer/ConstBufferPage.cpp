#include "ConstBufferPage.h"
#include "../Engine/Engine.h"

ConstBufferPage::ConstBufferPage(UINT64 _capacity) : capacity(_capacity)
{
	auto prop = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD); // ヒーププロパティ
	auto desc = CD3DX12_RESOURCE_DESC::Buffer(_capacity); // リソースの設定

	auto hr = Engine::GetInstance()->Device()->CreateCommittedResource(&prop, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(buffer.GetAddressOf()));
	if (FAILED(hr))
	{
		OutputDebugStringW(L"定数バッファページの生成に失敗\n");
		return;
	}

	void* ptr = nullptr;
	hr = buffer->Map(0, nullptr, &ptr);
	if (FAILED(hr))
	{
		OutputDebugStringW(L"定数バッファページのマッピングに失敗\n");
		return;
	}

	mapped = static_cast<char*>(ptr);
	gpuBase = buffer->GetGPUVirtualAddress();
	isValid = true;
}

ConstBufferPage::~ConstBufferPage()
{
	if (mapped != nullptr)
	{
		buffer->Unmap(0, nullptr);
		mapped = nullptr;
	}
}

bool ConstBufferPage::Allocate(UINT64 _size, UINT64& _outOffset)
{
	std::lock_guard<std::mutex> lock(mutex);

	// 同じサイズの返却済みブロックがあれば、それを使う
	auto it = freeBlocks.find(_size);
	if (it != freeBlocks.end() && !it->second.empty())
	{
		_outOffset = it->second.back();
		it->second.pop_back();
		return true;
	}

	if (used + _size > capacity)
	{
		return false; // このページはいっぱい
	}

	_outOffset = used;
	used += _size;
	return true;
}

void ConstBufferPage::Free(UINT64 _offset, UINT64 _size)
{
	std::lock_guard<std::mutex> lock(mutex);
	freeBlocks[_size].push_back(_offset);
}
