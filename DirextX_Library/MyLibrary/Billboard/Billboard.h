#pragma once
#include "../Object3D/Object3D.h"
#include "../ShaderStruct/ShaderStruct.h"
#include <memory>
#include "../Texture/TextureLoader.h"
#include "../DescriptorHeap/DescriptorHeap.h"
#include "../Window/Window.h"

class VertexBuffer;
class ConstBuffer;
class PipelineState;
class RootSignature;
class IndexBuffer;
struct Size;

struct BillboardCamera
{
	Vector4 billboardCameraPosition;
	Vector4 billboardCameraUp;
};

class Billboard : public Object3D
{
public:
	Billboard();
	~Billboard();

	/// <summary>
	/// ビルボードに使う画像のロードや設定をする
	/// </summary>
	/// <param name="_path">ファイルパス</param>
	/// <returns>結果 : true : 成功 false : 失敗</returns>
	ResultErrorHandle Load(const std::string& _path);

	/// <summary>
	///	ビルボードのタイプを設定することが出来る関数
	/// </summary>
	/// <param name="_yBillboard">true : Y軸回転ビルボードにする false : 全ての方向に対してビルボードをする</param>
	void SetBillBoardType(bool _yBillboard);

	/// <summary>
	/// 画像の切り抜き位置とそこからの描画範囲を設定する関数
	/// *** 注意！！ 切り抜きは元画像のサイズを参照しているため、SetSizeで画像の大きさを変更しても元画像のサイズを参照します
	/// 画面に描画される画像の大きさはSetSizeで参照した値のまま表示されます
	/// </summary>
	/// <param name="_startX">開始座標</param>
	/// <param name="_startY">開始座標</param>
	/// <param name="_width">横の長さ</param>
	/// <param name="_height">縦の長さ</param>
	void SetRect(float _startX, float _startY, float _width, float _height);
	/// <summary>
	/// 画像の切り抜き位置とそこからの描画範囲を設定する関数
	///  *** 注意！！ 切り抜きは元画像のサイズを参照しているため、SetSizeで画像の大きさを変更しても元画像のサイズを参照します
	/// 画面に描画される画像の大きさはSetSizeで参照した値のまま表示されます
	/// </summary>
	/// <param name="_rect">開始座標X,開始座標Y,横の長さ、縦の長さの順番</param>
	void SetRect(const Vector4& _rect);
	/// <summary>
	/// uv指定でSetRectが出来るようにする。
	/// あまり使う機会はないと思われる
	/// </summary>
	/// <param name="_rect">開始座標X,開始座標Y,横の長さ、縦の長さの順番 : これのピクセル指定ではなくUV指定ver</param>
	void SetRectUV(const Vector4& _rect);

	void CalculateBoundingBox() override;

	void SetBlendMode(BlendState _state);
	bool IsTransparent() const override { return blendState != BlendState::NO_BLEND; }

	// ---------------- インスタンシング ----------------
	// InstanceBatch を渡すと、このモデル1つが、バッチに登録された全インスタンスを描画する(使い方は InstanceBatch.h)
	//  ・Load の前でも後でもよい。ただし SetShader より先に呼ぶこと
	//    (カスタムシェーダーのパイプラインは、SetShader の時点の入力レイアウトで作られる)
	//  ・カスタムシェーダーの VS は、INSTANCED 版を使うこと
	//  ・nullptr を渡すと、通常の描画に戻る
	void EnableInstancing(std::shared_ptr<InstanceBatch> _batch) override;

	bool SetShader(std::shared_ptr<Shader> _shader);

private:

	// パーティクルの描画で、頂点・テクスチャ・ルートシグネチャなどを使う
	friend class ParticleRenderer;

	void Update()override;
	void Draw()override;

	void VertexMapping(const Camera3D* _camera)override;
	void DrawMeshes(RootSignature* _rootSignature, PipelineState* _pipelineState,bool _customConstants = false);
	void RebuildPipelinesForInstancing();
	const wchar_t* DefaultVsPath() const;
	D3D12_INPUT_LAYOUT_DESC CurrentInputLayout() const;
	// ShaderSupport : カスタムシェーダー用のパイプライン情報
	ShaderPipelineParams GetShaderPipelineParams() const override;

	void SetPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology, std::wstring _VSfilePath, std::string _VSentryPoint, std::wstring _PSfilePath, std::string _PSentryPoint);
	void SetYBillBoardPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology, std::wstring _VSfilePath, std::string _VSentryPoint, std::wstring _PSfilePath, std::string _PSentryPoint);
	void SetAllBillBoardPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology,std::wstring _VSfilePath,std::string _VSentryPoint,std::wstring _PSfilePath,std::string _PSentryPoint);

	DirectX::XMMATRIX YBillBoardMatrix(const Camera3D* _camera);
	DirectX::XMMATRIX AllBillBoardMatrix(const Camera3D* _camera);

	void SetCurrentPipeLineState();

	std::unique_ptr<VertexBuffer> vertexBuffer;
	std::unique_ptr<RootSignature> rootSignature;
	std::shared_ptr<PipelineState> currentPipelineState;
	std::shared_ptr<PipelineState> pipelineState;
	std::shared_ptr<PipelineState> yBillBoardPipelineState;
	std::shared_ptr<PipelineState> allBillBoardPipelineState;
	std::unique_ptr<PipelineState> wireFramePipelineState;
	std::unique_ptr<IndexBuffer> indexBuffer;
	std::vector<Vertex>vertices;

	std::vector<std::shared_ptr<ConstBuffer>> constBuffer;
	std::vector<std::shared_ptr<ConstBuffer>> billBoardCameraConstBuffer;

	Vector4 uvRect;
	Size textureSize = Size();

	TextureData textureData;

	// SRV
	DescriptorHandle* descriptorHandle = nullptr;

	bool yBillBoard;

	BlendState blendState = BlendState::NO_BLEND;
};
