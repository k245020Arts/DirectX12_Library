#include "InstanceBatch.h"
#include "../Engine/Engine.h"
#include "../Camera3D/Camera3D.h"
#include <algorithm>
#include <cfloat>
#include <cstring>
#include <map>
#include <mutex>

namespace
{
	inline float MinF(float a, float b) { return a < b ? a : b; }
	inline float MaxF(float a, float b) { return a > b ? a : b; }

	// 境界が未設定のインスタンスを「常に見える」にするための、十分に大きな値
	constexpr float HugeValue = 1.0e30f;
}

InstanceBatch::InstanceBatch(UINT _capacity)
{
	capacity = _capacity > 0 ? _capacity : 1;
	instances.reserve(capacity);
	worldBoxes.reserve(capacity);
	visible.reserve(capacity);
}

InstanceBatch::~InstanceBatch()
{
}

// ---------------------------------------------------------------------------
//  登録・更新
// ---------------------------------------------------------------------------

InstanceBatch::Id InstanceBatch::Add(const Matrix& _world, const Vector3& _userData, const Vector4& _color)
{
	if (instances.size() >= capacity)
	{
		OutputDebugStringW(L"InstanceBatch::Add: 最大数に達しています\n");
		return InvalidId;
	}

	Instance inst;
	DirectX::XMStoreFloat4x4(&inst.world, _world);
	inst.userData = _userData;
	inst.color = _color;
	inst.active = true;

	instances.push_back(inst);
	worldBoxes.emplace_back();
	UpdateWorldBox(instances.size() - 1);
	wholeDirty = true;

	return static_cast<Id>(instances.size() - 1);
}

InstanceBatch::Id InstanceBatch::Add(const Transform& _transform, const Vector3& _userData)
{
	const Matrix world = Matrix::Scale(_transform.scale) * Matrix::Rotation(_transform.rotation) * Matrix::Translation(_transform.position);
	return Add(world, _userData);
}

bool InstanceBatch::SetWorld(Id _id, const Matrix& _world)
{
	if (_id >= instances.size())
	{
		return false;
	}
	DirectX::XMStoreFloat4x4(&instances[_id].world, _world);
	UpdateWorldBox(_id);
	wholeDirty = true;
	return true;
}

bool InstanceBatch::SetWorld(Id _id, const Transform& _transform)
{
	const Matrix world = Matrix::Scale(_transform.scale) * Matrix::Rotation(_transform.rotation) * Matrix::Translation(_transform.position);
	return SetWorld(_id, world);
}

bool InstanceBatch::SetUserData(Id _id, const Vector3& _userData)
{
	if (_id >= instances.size())
	{
		return false;
	}
	instances[_id].userData = _userData;
	return true;
}

bool InstanceBatch::SetActive(Id _id, bool _active)
{
	if (_id >= instances.size())
	{
		return false;
	}
	instances[_id].active = _active;
	wholeDirty = true;
	return true;
}

Matrix InstanceBatch::GetWorld(Id _id) const
{
	if (_id >= instances.size())
	{
		return Matrix();
	}
	return Matrix(DirectX::XMLoadFloat4x4(&instances[_id].world));
}

void InstanceBatch::Clear()
{
	instances.clear();
	worldBoxes.clear();
	wholeDirty = true;
}

// ---------------------------------------------------------------------------
//  境界
// ---------------------------------------------------------------------------

void InstanceBatch::SetLocalBounds(const FrustumCulling::BoundingBox& _bounds)
{
	localBounds = _bounds;
	hasLocalBounds = true;
	UpdateAllWorldBoxes();
}

void InstanceBatch::SetBoundsMargin(const Vector3& _margin)
{
	boundsMargin = _margin;
	UpdateAllWorldBoxes();
}

void InstanceBatch::UpdateAllWorldBoxes()
{
	for (size_t i = 0; i < instances.size(); ++i)
	{
		UpdateWorldBox(i);
	}
	wholeDirty = true;
}

void InstanceBatch::UpdateWorldBox(size_t _index)
{
	FrustumCulling::BoundingBox& box = worldBoxes[_index];
	box = FrustumCulling::BoundingBox(); // min = +FLT_MAX / max = -FLT_MAX に戻す

	if (!hasLocalBounds)
	{
		// 境界が分からないものは、常に見える扱いにする
		box.min.x = box.min.y = box.min.z = -HugeValue;
		box.max.x = box.max.y = box.max.z = HugeValue;
		return;
	}

	const Matrix world(DirectX::XMLoadFloat4x4(&instances[_index].world));

	for (int i = 0; i < 8; ++i)
	{
		const Vector3 corner(
			(i & 1) ? localBounds.max.x : localBounds.min.x,
			(i & 2) ? localBounds.max.y : localBounds.min.y,
			(i & 4) ? localBounds.max.z : localBounds.min.z);

		const Vector3 p = world.TransformPoint(corner);

		box.min.x = MinF(box.min.x, p.x);
		box.min.y = MinF(box.min.y, p.y);
		box.min.z = MinF(box.min.z, p.z);

		box.max.x = MaxF(box.max.x, p.x);
		box.max.y = MaxF(box.max.y, p.y);
		box.max.z = MaxF(box.max.z, p.z);
	}

	box.min.x -= boundsMargin.x;
	box.min.y -= boundsMargin.y;
	box.min.z -= boundsMargin.z;

	box.max.x += boundsMargin.x;
	box.max.y += boundsMargin.y;
	box.max.z += boundsMargin.z;
}

const FrustumCulling::BoundingBox& InstanceBatch::GetWholeBounds()
{
	if (wholeDirty)
	{
		wholeBounds = FrustumCulling::BoundingBox();
		for (size_t i = 0; i < instances.size(); ++i)
		{
			if (!instances[i].active)
			{
				continue;
			}
			const FrustumCulling::BoundingBox& b = worldBoxes[i];
			wholeBounds.min.x = MinF(wholeBounds.min.x, b.min.x);
			wholeBounds.min.y = MinF(wholeBounds.min.y, b.min.y);
			wholeBounds.min.z = MinF(wholeBounds.min.z, b.min.z);

			wholeBounds.max.x = MaxF(wholeBounds.max.x, b.max.x);
			wholeBounds.max.y = MaxF(wholeBounds.max.y, b.max.y);
			wholeBounds.max.z = MaxF(wholeBounds.max.z, b.max.z);
		}
		wholeDirty = false;
	}
	return wholeBounds;
}

// ---------------------------------------------------------------------------
//  カリングと GPU への転送
// ---------------------------------------------------------------------------

bool InstanceBatch::EnsureBuffers(View& _view, UINT _maxEntries)
{
	if (_view.created)
	{
		return _view.ok;
	}
	_view.created = true; // 失敗しても、毎フレーム作り直さない

	const UINT64 size = static_cast<UINT64>(_maxEntries) * sizeof(InstanceGPUData);
	auto* device = Engine::GetInstance()->Device();

	const CD3DX12_HEAP_PROPERTIES heapProp(D3D12_HEAP_TYPE_UPLOAD);
	const CD3DX12_RESOURCE_DESC resourceDesc = CD3DX12_RESOURCE_DESC::Buffer(size);

	for (int i = 0; i < FRAME_BUFFER_COUNT; ++i)
	{
		HRESULT hr = device->CreateCommittedResource(
			&heapProp,
			D3D12_HEAP_FLAG_NONE,
			&resourceDesc,
			D3D12_RESOURCE_STATE_GENERIC_READ,
			nullptr,
			IID_PPV_ARGS(_view.resource[i].GetAddressOf()));

		if (FAILED(hr))
		{
			OutputDebugStringW(L"InstanceBatch: インスタンス用バッファの生成に失敗\n");
			return false;
		}

		// アップロードヒープは、マップしたままにしてよい(毎フレーム Map / Unmap しない)
		void* ptr = nullptr;
		hr = _view.resource[i]->Map(0, nullptr, &ptr);
		if (FAILED(hr))
		{
			OutputDebugStringW(L"InstanceBatch: インスタンス用バッファのマップに失敗\n");
			return false;
		}

		_view.mapped[i] = static_cast<InstanceGPUData*>(ptr);
		_view.view[i].BufferLocation = _view.resource[i]->GetGPUVirtualAddress();
		_view.view[i].SizeInBytes = static_cast<UINT>(size);
		_view.view[i].StrideInBytes = static_cast<UINT>(sizeof(InstanceGPUData));
	}

	_view.ok = true;
	return true;
}

UINT InstanceBatch::Cull(View& _view, UINT _maxEntries, const FrustumCulling& _frustum, UINT _frameIndex, bool _withGroundShadow)
{
	_view.drawCount = 0;

	if (_frameIndex >= static_cast<UINT>(FRAME_BUFFER_COUNT) || !EnsureBuffers(_view, _maxEntries))
	{
		return 0;
	}

	// 並べ替えるときの、奥行きの基準
	const bool sort = sortBackToFront && &_view == &mainView;
	Vector3 cameraPos;
	Vector3 forward;
	if (sort)
	{
		const Camera3D* camera = Camera3D::GetInstance();
		cameraPos = camera->GetPosition();
		forward = (camera->GetTarget() - cameraPos).Normalize();
	}

	visible.clear();
	for (size_t i = 0; i < instances.size(); ++i)
	{
		const Instance& inst = instances[i];
		if (!inst.active || !_frustum.isBoxInFrustum(worldBoxes[i]))
		{
			continue;
		}

		float depth = 0.0f;
		if (sort)
		{
			const Vector3 position(inst.world._41, inst.world._42, inst.world._43);
			depth = (position - cameraPos).Dot(forward);
		}
		visible.emplace_back(depth, i);
	}

	if (sort)
	{
		// 奥から手前へ。同じ奥行きは登録順のまま(ちらつき防止)
		std::stable_sort(visible.begin(), visible.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
	}

	auto& out = _view.data;
	out.clear();
	for (const auto& entry : visible)
	{
		const Instance& inst = instances[entry.second];

		InstanceGPUData data;
		data.world = inst.world;
		data.param = DirectX::XMFLOAT4(0.0f, inst.userData.x, inst.userData.y, inst.userData.z);
		data.color = inst.color;
		out.push_back(data);
	}

	if (_withGroundShadow)
	{
		// 地面の影用に、同じものをもう一度。param.x = 1 が影(頂点シェーダーが影の行列を掛ける)
		const size_t body = out.size();
		for (size_t i = 0; i < body; ++i)
		{
			InstanceGPUData shadowData = out[i];
			shadowData.param.x = 1.0f;
			out.push_back(shadowData);
		}
	}

	const size_t count = out.size() < _maxEntries ? out.size() : static_cast<size_t>(_maxEntries);
	for (bool& dirty : _view.dirty)
	{
		dirty = true;
	}

	_view.drawCount = static_cast<UINT>(count);
	return _view.drawCount;
}

UINT InstanceBatch::CullMain(const FrustumCulling& _frustum, UINT _frameIndex, bool _groundShadow)
{
	return Cull(mainView, capacity * 2, _frustum, _frameIndex, _groundShadow);
}

UINT InstanceBatch::CullShadow(const FrustumCulling& _frustum, UINT _frameIndex)
{
	return Cull(shadowView, capacity, _frustum, _frameIndex, false);
}

void InstanceBatch::Bind(View& _view, ID3D12GraphicsCommandList* _commandList, const D3D12_VERTEX_BUFFER_VIEW& _meshVertexBuffer, UINT _frameIndex)
{
	if (_frameIndex >= static_cast<UINT>(FRAME_BUFFER_COUNT))
	{
		return;
	}

	// 描画で実際に使うバッファへ、ここで転送する。
	// (Cull は Update 中に呼ばれることがあり、その時点のフレーム番号は描画時と違う)
	if (_view.ok && _view.dirty[_frameIndex])
	{
		if (_view.drawCount > 0)
		{
			std::memcpy(_view.mapped[_frameIndex], _view.data.data(), _view.drawCount * sizeof(InstanceGPUData));
		}
		_view.dirty[_frameIndex] = false;
	}

	const D3D12_VERTEX_BUFFER_VIEW views[2] = { _meshVertexBuffer, _view.view[_frameIndex] };
	_commandList->IASetVertexBuffers(0, 2, views);
}

void InstanceBatch::BindMain(ID3D12GraphicsCommandList* _commandList, const D3D12_VERTEX_BUFFER_VIEW& _meshVertexBuffer, UINT _frameIndex)
{
	Bind(mainView, _commandList, _meshVertexBuffer, _frameIndex);
}

void InstanceBatch::BindShadow(ID3D12GraphicsCommandList* _commandList, const D3D12_VERTEX_BUFFER_VIEW& _meshVertexBuffer, UINT _frameIndex)
{
	Bind(shadowView, _commandList, _meshVertexBuffer, _frameIndex);
}

// ---------------------------------------------------------------------------
//  入力レイアウト
// ---------------------------------------------------------------------------

D3D12_INPUT_LAYOUT_DESC InstanceBatch::MakeInputLayout(const D3D12_INPUT_LAYOUT_DESC& _base)
{
	// 元のレイアウト(static な配列)ごとに1回だけ作る。map のノードは動かないので、ポインタは使い続けてよい
	static std::mutex mutex;
	static std::map<const D3D12_INPUT_ELEMENT_DESC*, std::vector<D3D12_INPUT_ELEMENT_DESC>> cache;

	std::lock_guard<std::mutex> lock(mutex);

	auto it = cache.find(_base.pInputElementDescs);
	if (it == cache.end())
	{
		std::vector<D3D12_INPUT_ELEMENT_DESC> elements(_base.pInputElementDescs, _base.pInputElementDescs + _base.NumElements);

		// スロット1 : インスタンスごとに1回進む。HLSL の INSTANCEWORLD0〜3 / INSTANCEPARAM
		for (UINT i = 0; i < 4; ++i)
		{
			elements.push_back({ "INSTANCEWORLD", i, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, i * 16, D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 });
		}
		elements.push_back({ "INSTANCEPARAM", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 64, D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 });
		elements.push_back({ "INSTANCECOLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 80, D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 });

		it = cache.emplace(_base.pInputElementDescs, std::move(elements)).first;
	}

	D3D12_INPUT_LAYOUT_DESC layout = {};
	layout.pInputElementDescs = it->second.data();
	layout.NumElements = static_cast<UINT>(it->second.size());
	return layout;
}
