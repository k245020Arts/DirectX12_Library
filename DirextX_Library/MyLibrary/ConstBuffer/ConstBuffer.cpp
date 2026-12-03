#include "ConstBuffer.h"
#include "ConstBufferPool.h"
#include "../Engine/Engine.h"
#include <cstring>

ConstBuffer::ConstBuffer(size_t size)
{
    const UINT64 align = D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;
    sizeAligned = (size + (align - 1)) & ~(align - 1); // alignに切り上げる.

    page = ConstBufferPool::GetInstance()->Allocate(sizeAligned, offset);

    if (!page)
    {
        OutputDebugStringW(L"定数バッファの確保に失敗\n");
        return;
    }

    // 返却された領域を再利用すると古い値が残っているので、0で埋めてから渡す
    // (以前の専用リソースは作りたてで0だったので、それと同じ状態にする)
    std::memset(GetPtr(), 0, static_cast<size_t>(sizeAligned));

    m_Desc = {};
    m_Desc.BufferLocation = page->GpuBase() + offset;
    m_Desc.SizeInBytes = UINT(sizeAligned);

    isSuccess = true;
}

ConstBuffer::~ConstBuffer()
{
    if (page)
    {
        page->Free(offset, sizeAligned);
    }
}

bool ConstBuffer::IsValid()
{
    return isSuccess;
}

D3D12_GPU_VIRTUAL_ADDRESS ConstBuffer::GetAddress() const
{
    return m_Desc.BufferLocation;
}

const D3D12_CONSTANT_BUFFER_VIEW_DESC& ConstBuffer::ViewDesc() const
{
    return m_Desc;
}

void* ConstBuffer::GetPtr() const
{
    if (!page)
    {
        return nullptr;
    }
    return page->Mapped() + offset;
}
