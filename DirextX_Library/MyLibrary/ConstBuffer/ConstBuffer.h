#pragma once
#include "../../DirectX12_Library/d3dx12.h"
#include "../Comptr.h"
#include <memory>

class ConstBufferPage;

// 定数バッファ。実体は ConstBufferPool が持つ大きなバッファの一部を借りている
class ConstBuffer
{
public:
    ConstBuffer(size_t size); // コンストラクタで定数バッファを確保
    ~ConstBuffer(); // 借りていた領域を返す
    bool IsValid(); // バッファ確保に成功したかを返す
    D3D12_GPU_VIRTUAL_ADDRESS GetAddress() const; // バッファのGPU上のアドレスを返す
    const D3D12_CONSTANT_BUFFER_VIEW_DESC& ViewDesc()const; // 定数バッファビューを返す

    void* GetPtr() const; // 定数バッファにマッピングされたポインタを返す

    template<typename T>
    T* GetPtr()
    {
        return (T*)(GetPtr());
    }

private:
    bool isSuccess = false; // 定数バッファ確保に成功したか
    std::shared_ptr<ConstBufferPage> page; // 借りているページ(ページより先に消えないよう、ここでも持つ)
    UINT64 offset = 0; // ページ内の位置
    UINT64 sizeAligned = 0; // 256バイトに切り上げたサイズ
    D3D12_CONSTANT_BUFFER_VIEW_DESC m_Desc = {}; // 定数バッファビューの設定

    ConstBuffer(const ConstBuffer&) = delete;
    void operator = (const ConstBuffer&) = delete;
};
