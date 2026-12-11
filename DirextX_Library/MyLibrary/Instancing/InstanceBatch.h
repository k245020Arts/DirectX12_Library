#pragma once
#include <cstdint>
#include <utility>
#include <vector>
#include <d3d12.h>
#include "../Comptr.h"
#include "../Helper/Helper.h"
#include "../ShaderStruct/ShaderStruct.h"
#include "../FrustumCulling/FrustumCulling.h"

// ============================================================================
//  InstanceBatch : 同じモデルを大量に描くための「インスタンスの集まり」
//
//  使い方(FBXModel の場合)
//
//    auto batch = std::make_shared<InstanceBatch>(2500);          // 最大数
//    batch->SetBoundsMargin(Vector3(120, 0, 120));                // VSで頂点を動かすなら、その分の余裕
//
//    auto model = new FBXModel();
//    model->EnableInstancing(batch);                              // Load の前でも後でもよい。SetShader より先に
//    model->Load("data/DemoScene/1_Grass.fbx", false, true);
//    model->SetShader(grassInstancedShader);                      // VS は *Instanced* 版を使う
//    model->EnableShader(true);
//    model->SetGroundShadow(true);
//
//    InstanceBatch::Id id = batch->Add(Matrix::Scale(s) * Matrix::Rotation(r) * Matrix::Translation(p));
//    batch->SetWorld(id, newWorld);                               // 動かすとき
//    batch->SetActive(id, false);                                 // 消すとき
//
//  ・この FBXModel 1つが、バッチ全体の描画を担当する(モデル自身の transform は使われない)
//  ・インスタンスのワールド行列は「完全なワールド行列」で渡す
//  ・毎フレーム、画面内(メインカメラ)のものだけを GPU に送り、1回の DrawIndexedInstanced で描く
//  ・影用(ライトカメラ)は、ライトの視錐台でカリングして、別のバッファに送る
//  ・ボーンは全インスタンスで共有する(同じアニメーション・同じ姿勢で描かれる)
//
//  半透明(アルファブレンド)で描くとき
//    batch->SetSortBackToFront(true);   // 奥のインスタンスから順に描く
//    Billboard は SetBlendMode(BlendState::ALPHA) のとき自動で有効になるので、呼ばなくてよい
//    (並べ替えはバッチの中だけ。別のバッチ・別のオブジェクトとは、オブジェクト単位の順になる)
//
//  GPU に送るデータ(InstanceGPUData)
//    world : XMMATRIX と同じ並び(行ベクトル規約)のワールド行列
//    param : x = 地面の影フラグ(InstanceBatch が書く。0 or 1)、y / z / w = ユーザーデータ(自由)
//  HLSL からは、ResolveWorld(input) / ResolveShadowNo(input, instNo) / ResolveUserData(input) で読む
//  (BasicShaderHeader.hlsli を参照。INSTANCED を define すると、入力にインスタンスデータが増える)
// ============================================================================

struct InstanceGPUData
{
	DirectX::XMFLOAT4X4 world; // INSTANCEWORLD0〜3
	DirectX::XMFLOAT4 param;   // INSTANCEPARAM
	DirectX::XMFLOAT4 color;   // INSTANCECOLOR
};
static_assert(sizeof(InstanceGPUData) == 96, "InstanceGPUData のサイズは入力レイアウトと合わせること");

class InstanceBatch
{
public:
	using Id = uint32_t;
	static constexpr Id InvalidId = 0xFFFFFFFFu;

	// _capacity : 登録できる最大数(GPU のバッファは、最初の描画のときにこの数で作る)
	explicit InstanceBatch(UINT _capacity);
	~InstanceBatch();

	// ---------------- 登録・更新(CPU側) ----------------
	// 満杯のときは InvalidId
	Id Add(const Matrix& _world, const Vector3& _userData = Vector3(), const Vector4& _color = Vector4(1.0f, 1.0f, 1.0f, 1.0f));
	Id Add(const Transform& _transform, const Vector3& _userData = Vector3());

	bool SetWorld(Id _id, const Matrix& _world);
	bool SetWorld(Id _id, const Transform& _transform);
	bool SetUserData(Id _id, const Vector3& _userData);

	// false にすると、描画もカリングもされない(Id はそのまま残る)
	bool SetActive(Id _id, bool _active);

	Matrix GetWorld(Id _id) const;
	void Clear();

	UINT GetCount() const { return static_cast<UINT>(instances.size()); }
	UINT GetCapacity() const { return capacity; }

	// true : 画面内のインスタンスを、カメラから遠い順に並べて描く(半透明用。影の描画は並べ替えない)
	void SetSortBackToFront(bool _enable) { sortBackToFront = _enable; }
	bool IsSortBackToFront() const { return sortBackToFront; }

	// ---------------- 境界(カリング用) ----------------
	// モデル1個ぶんのローカルAABB。FBXModel / Polygon3D の EnableInstancing が自動で設定する。
	// 設定されていないと、そのインスタンスは常に「見える」扱いになる
	void SetLocalBounds(const FrustumCulling::BoundingBox& _bounds);

	// ワールド空間で、AABB を各軸に広げる量。頂点シェーダーで頂点を動かすとき(風・揺れなど)に、
	// 動いた先まで含めるために使う。広げないと、画面の端で早めに消える
	void SetBoundsMargin(const Vector3& _margin);

	// 全インスタンスを囲む AABB(Object3DManager のオブジェクト単位のカリングに使う)
	const FrustumCulling::BoundingBox& GetWholeBounds();

	// ---------------- 毎フレーム(描画側が呼ぶ) ----------------
	// 画面内のインスタンスだけを集める(GPU のバッファへの転送は Bind のとき)。戻り値は、DrawIndexedInstanced に渡す数。
	//   _groundShadow が true のとき、同じ数だけ「地面の影用」のデータを後ろに足す(戻り値は2倍)
	UINT CullMain(const FrustumCulling& _frustum, UINT _frameIndex, bool _groundShadow);
	// 影の描画用(ライトの視錐台)。地面の影は足さない
	UINT CullShadow(const FrustumCulling& _frustum, UINT _frameIndex);

	UINT GetMainDrawCount() const { return mainView.drawCount; }
	UINT GetShadowDrawCount() const { return shadowView.drawCount; }

	// スロット0 = メッシュの頂点バッファ、スロット1 = インスタンスのバッファ として設定する
	void BindMain(ID3D12GraphicsCommandList* _commandList, const D3D12_VERTEX_BUFFER_VIEW& _meshVertexBuffer, UINT _frameIndex);
	void BindShadow(ID3D12GraphicsCommandList* _commandList, const D3D12_VERTEX_BUFFER_VIEW& _meshVertexBuffer, UINT _frameIndex);

	// 元の入力レイアウトに、インスタンス用の入力(スロット1)を足したレイアウトを返す。
	// 同じ _base からは、いつも同じ配列を指すレイアウトが返る(PSO に渡してよい)
	static D3D12_INPUT_LAYOUT_DESC MakeInputLayout(const D3D12_INPUT_LAYOUT_DESC& _base);

private:
	InstanceBatch(const InstanceBatch&) = delete;
	InstanceBatch& operator=(const InstanceBatch&) = delete;

	struct Instance
	{
		DirectX::XMFLOAT4X4 world;
		Vector3 userData;
		Vector4 color;
		bool active = true;
	};

	// 1つの視点(メインカメラ / ライト)ぶんの GPU バッファ。フレームごとに別のバッファを使う
	struct View
	{
		ComPtr<ID3D12Resource> resource[FRAME_BUFFER_COUNT];
		InstanceGPUData* mapped[FRAME_BUFFER_COUNT] = {};
		D3D12_VERTEX_BUFFER_VIEW view[FRAME_BUFFER_COUNT] = {};
		bool created = false;
		bool ok = false;
		UINT drawCount = 0;
		std::vector<InstanceGPUData> data;      // 今回描く分(CPU側)
		bool dirty[FRAME_BUFFER_COUNT] = {};    // まだ転送していないバッファ
	};

	bool EnsureBuffers(View& _view, UINT _maxEntries);
	UINT Cull(View& _view, UINT _maxEntries, const FrustumCulling& _frustum, UINT _frameIndex, bool _withGroundShadow);
	void Bind(View& _view, ID3D12GraphicsCommandList* _commandList, const D3D12_VERTEX_BUFFER_VIEW& _meshVertexBuffer, UINT _frameIndex);
	void UpdateWorldBox(size_t _index);
	void UpdateAllWorldBoxes();

	UINT capacity = 0;
	std::vector<Instance> instances;
	std::vector<FrustumCulling::BoundingBox> worldBoxes; // instances と同じ並び

	bool hasLocalBounds = false;
	FrustumCulling::BoundingBox localBounds;
	Vector3 boundsMargin = Vector3();

	FrustumCulling::BoundingBox wholeBounds;
	bool wholeDirty = true;

	View mainView;
	View shadowView;
	std::vector<std::pair<float, size_t>> visible; // 画面内のもの(奥行き, 番号)
	bool sortBackToFront = false;
};
