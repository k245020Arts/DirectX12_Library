#include "ConstBufferPool.h"
#include <algorithm>

std::shared_ptr<ConstBufferPage> ConstBufferPool::Allocate(UINT64 _size, UINT64& _outOffset)
{
	std::lock_guard<std::mutex> lock(mutex);

	// 新しいページから順に、空きを探す
	for (auto it = pages.rbegin(); it != pages.rend(); ++it)
	{
		if ((*it)->Allocate(_size, _outOffset))
		{
			return *it;
		}
	}

	// どのページにも空きがなければ、新しく作る(1ページより大きい要求は、専用のページにする)
	auto page = std::make_shared<ConstBufferPage>((std::max)(PAGE_SIZE, _size));
	if (!page->IsValid() || !page->Allocate(_size, _outOffset))
	{
		return nullptr;
	}

	pages.push_back(page);
	return page;
}
