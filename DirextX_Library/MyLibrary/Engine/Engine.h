#pragma once
#include <string>
#include <vector>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include<wrl.h>
#include <DirectXTex.h>
#include "../../DirectX12_Library/d3dx12.h"

//ライブラリのリンク
#pragma comment(lib,"d3d12.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"d3dcompiler.lib")
#pragma comment(lib,"DirectXTex.lib")

#include "../Window/Window.h"
#include "../Comptr.h"
#include "../SingleTon/SingletonBase.h"
#include "../Helper/Helper.h"

struct DescriptorHandle;

class Engine : public SingletonBase<Engine>
{
public:

	~Engine();

	bool Init(const HWND _hwnd, const Size& _size); // エンジン初期化

	void BeginRender();
	void EndRender();
	void BindBackBuffer(const Vector4& clearColor);
	void ResetViewport();

	void CopyDepthBuffer();
	DescriptorHandle* GetDepthSRV();

	ID3D12Device6* Device();
	ID3D12GraphicsCommandList* CommandList();
	ID3D12CommandQueue* CommandQueue();
	UINT CurrentBackBufferIndex();

	const Size& GetWindowSize() { return windowSize; }

	void UploadTexture(ID3D12Resource* uploadBuffer, ID3D12Resource* textureBuffer, const D3D12_TEXTURE_COPY_LOCATION& src, const D3D12_TEXTURE_COPY_LOCATION& dst);
	D3D12_CPU_DESCRIPTOR_HANDLE GetDSVHandle() const;

private:

	void CreateDebugLayer(); //デバックレイヤーの生成
	bool CreateDevice(ComPtr<IDXGIAdapter> _adapter); // デバイスを生成
	ComPtr<IDXGIAdapter> CreateAdapter(); //アダプターの生成
	bool CreateCommandQueue(); // コマンドキューを生成
	bool CreateSwapChain(); // スワップチェインを生成
	bool CreateCommandList(); // コマンドリストとコマンドアロケーターを生成
	bool CreateFence(); // フェンスを生成
	void CreateViewPort(); // ビューポートを生成
	void CreateScissorRect(); // シザー矩形を生成

	HWND hwnd;
	Size windowSize = Size();
	UINT currentBackBufferIndex = 0;

	ComPtr<ID3D12Debug> debugController = nullptr;
	ComPtr<ID3D12Device6> pDevice = nullptr; 
	ComPtr<IDXGIAdapter> tmpAdapter = nullptr;
	ComPtr<IDXGIFactory6> dxgiFactory = nullptr; //アダプターの列挙をするためのオブジェクト1
	ComPtr<ID3D12CommandQueue> commandQueue = nullptr; 
	ComPtr<IDXGISwapChain3> swapChain = nullptr; 
	std::vector<ComPtr<ID3D12CommandAllocator>> commandAllocator = { nullptr };
	ComPtr<ID3D12CommandAllocator> uploadCommandAllocator = nullptr;
	ComPtr<ID3D12GraphicsCommandList> commandList = nullptr;
	ComPtr<ID3D12GraphicsCommandList> uploadCommandList = nullptr;
	HANDLE m_fenceEvent = nullptr;
	ComPtr<ID3D12Fence> fence = nullptr;
	UINT64 m_fenceValue = 0;
	D3D12_VIEWPORT viewport; 
	D3D12_RECT scissor;

	bool CreateRenderTarget();
	bool CreateDepthBuffer();

	UINT m_RtvDescriptorSize = 0;
	ComPtr<ID3D12DescriptorHeap> pRtvHeap = nullptr;
	std::vector<ComPtr<ID3D12Resource>> pRenderTargets = { nullptr };
	std::vector<D3D12_RESOURCE_STATES> backBufferStates;

	UINT m_DsvDescriptorSize = 0;
	ComPtr<ID3D12DescriptorHeap> pDsvHeap = nullptr;
	ComPtr<ID3D12Resource> pDepthStencilBuffer = nullptr;

	// 深度のコピー先(シェーダーで読む用)。必要になったときに作る
	bool CreateDepthCopy();
	ComPtr<ID3D12Resource> pDepthCopy = nullptr;
	DescriptorHandle* depthSRV = nullptr;

	ID3D12Resource* currentRenderTarget = nullptr;

	void WaitRender();

	void EnableDRED();
	void PrintDRED(ID3D12Device* device);

	friend class SingletonBase<Engine>;
};
