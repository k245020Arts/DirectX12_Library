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
	float bloomIntensity; // 0 : Bloom ターゲットへ出力しない
	float blendType;      // 0 : そのまま / 1 : 色にアルファを掛ける(加算・減算) / 2 : 乗算
	Vector2 pad;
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

	// 0 より大きいと、Bloom ターゲットにも出力する(Load の前でも後でもよい)
	void SetBloomIntensity(float _intensity);

	// 描画に必要なものが揃っているか
	bool IsReady() const;

	// インスタンシングのカリングと描画を、今すぐ行う。
	// DetachFromManager した Billboard を、持ち主の Draw の中から描くときに使う
	void DrawInstances();

	Vector2 GetTextureSize() const;                    // 元画像の大きさ(ピクセル)
	Vector2 GetQuadSize() const;                       // 四角形の大きさ(SetRect の大きさ)
	const Vector4& GetUVRect() const { return uvRect; } // x,y : 開始UV / z,w : 幅と高さ

	// ---------------- インスタンシング ----------------
	// InstanceBatch を渡すと、このモデル1つが、バッチに登録された全インスタンスを描画する(使い方は InstanceBatch.h)
	//  ・Load の前でも後でもよい。ただし SetShader より先に呼ぶこと
	//    (カスタムシェーダーのパイプラインは、SetShader の時点の入力レイアウトで作られる)
	//  ・カスタムシェーダーの VS は、INSTANCED 版を使うこと
	//  ・nullptr を渡すと、通常の描画に戻る
	void EnableInstancing(std::shared_ptr<InstanceBatch> _batch) override;

	bool SetShader(std::shared_ptr<Shader> _shader);

private:

	void Update()override;
	void Draw()override;

	void VertexMapping(const Camera3D* _camera)override;
	void DrawMeshes(RootSignature* _rootSignature, PipelineState* _pipelineState,bool _customConstants = false);
	// 今の状態(インスタンシングの有無・ブレンド・Bloom)に合わせて、パイプラインを作る
	void BuildPipelines();
	std::shared_ptr<PipelineState> CreateBillboardPipeline(const wchar_t* _vsPath);
	void UpdateInstanceBounds();
	const wchar_t* DefaultVsPath() const;
	D3D12_INPUT_LAYOUT_DESC CurrentInputLayout() const;
	// ShaderSupport : カスタムシェーダー用のパイプライン情報
	ShaderPipelineParams GetShaderPipelineParams() const override;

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
	float bloomIntensity = 1.0f;
	bool textureFailed = false; // 画像の読み込みに失敗した(エラー表示にする)
};
