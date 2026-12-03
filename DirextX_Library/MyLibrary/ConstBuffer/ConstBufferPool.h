#pragma once
#include "../SingleTon/SingletonBase.h"
#include "ConstBufferPage.h"
#include <memory>
#include <mutex>
#include <vector>

class ConstBufferPool : public SingletonBase<ConstBufferPool>
{
public:
	// _size バイトを確保する。確保したページと、その中の位置を返す。失敗したら nullptr
	std::shared_ptr<ConstBufferPage> Allocate(UINT64 _size, UINT64& _outOffset);

private:
	ConstBufferPool() = default;

	static constexpr UINT64 PAGE_SIZE = 4ull * 1024 * 1024; // 1ページの大きさ(4MB)

	std::mutex mutex;
	std::vector<std::shared_ptr<ConstBufferPage>> pages;

	friend class SingletonBase<ConstBufferPool>;
};
