#pragma once
#include "../assimp/AssimpLoader.h"
#include <memory>
#include "../Object3D/Object3D.h"
#include "../Light/Light.h"
#include <unordered_map>
#include <type_traits>
#include "../Shadow/ShadowMap.h"
#include "../ConstBuffer/ConstBuffer.h"
#include "../ModelSettings/ModelSettings.h"

class VertexBuffer;
class PipelineState;
class RootSignature;
class IndexBuffer;
class Animator;
class ShadowCamera;

struct IKChain;

struct DescriptorHandle;

enum class RenderingMode
{
	Standard,
	PBR
};

// FBXModel のカスタムシェーダーが「どちらのルートシグネチャ（レジスタの並び）」で書かれているか
//  Standard : FBXModelPixelShader.hlsl と同じ並び（b0〜b6, t0〜t3 など）
//  PBR      : PBRPixelShader.hlsl と同じ並び（Standard に加えて b7, t4〜t6 が使える）
enum class CustomShaderBase
{
	Standard,
	PBR
};


struct NodeData
{
	std::wstring name;

	DirectX::XMFLOAT4X4 localTransform{};

	int parentIndex = -1;
	std::vector<uint32_t> children;

	// このノードに所属するメッシュのインデックス
	std::vector<uint32_t> meshIndices;
};

struct ModelData
{
	std::vector<Mesh> meshes;
	std::vector<AnimationData> animations;

	// スキニング用
	std::vector<BoneInfo> bones;
	std::unordered_map<std::wstring, uint32_t> boneMap;

	// アニメーション用のノード階層
	std::vector<NodeData> nodes;
	int rootNodeIndex = -1;

	// ルートノードの逆行列
	Matrix globalInverseTransform;

	// <モデル名>.fbx.json の内容（テクスチャ名・ノーマルマップ・スペキュラの設定）
	ModelSettings settings;
};

struct TextureSRVData
{
	DescriptorHandle* diffuseMap;
	DescriptorHandle* normalMap;
	DescriptorHandle* heightMap;

	//PBR用
	DescriptorHandle* metallicMap;
	DescriptorHandle* roughnessMap;
	DescriptorHandle* aoMap;

	//Dissolve
	DescriptorHandle* dissolveMap;
};

struct DissolveParam
{
	Vector3 color = Color::RGBToVector3(BLUE);
	float dissolveCount = 0;

	float enableDissolve = 0.0f;
	float speed = 0.2f;
	float pow = 20.0f;
	float padding;
};

// IKソルバーの種類
enum class IKSolverType
{
	TwoBone,	// 余弦定理。腕・脚向け（ノードをちょうど3つ指定する）
	CCD,		// 反復法。首・背骨・尻尾など、2関節以上の鎖向け
};

class FBXModel : public Object3D
{
public:

	FBXModel();
	~FBXModel();

	ResultErrorHandle Load(const std::string& _modelFilePath);
	ResultErrorHandle Load(const std::string& _modelFilePath, bool _uflip, bool _vflip);

	ResultErrorHandle Load(const wchar_t* _modelFilePath);
	ResultErrorHandle Load(const wchar_t* _modelFilePath, bool _uflip, bool _vflip);

	ResultErrorHandle LoadAnimation(const std::string& _animFilePath);
	ResultErrorHandle LoadAnimation(const std::wstring& _animFilePath);

	void Update();
	void Draw();

	void StandardDraw();
	void PBRDraw();

	Transform& GetTransform() { return transform; }

	void PlayAnimation(int animIndex, bool loop = true, float blendSeconds = 0.2f);
	void StopAnimation();
	void SetAnimationSpeed(float s);

	int GetAnimationIndex();
	bool GetAnimationPlaying();

	// ---- ノード情報（ワールド空間）----
	// 直近の Update の結果。他のモデルのノードを目標にするなら、そのモデルの Update を先に済ませておくこと
	Matrix  GetNodeWorldMatrix(const std::wstring& nodeName) const;
	Vector3 GetNodeWorldPosition(const std::wstring& nodeName) const;
	int     GetNodeIndex(const std::wstring& nodeName) const;
	const std::wstring& GetNodeName(int nodeIndex) const;
	int     GetNodeCount() const;

	// ---------------- IK ----------------
	// nodeNames: 付け根 → 先端 の順のノード名（TwoBone は3つ、CCD は2つ以上）
	// 戻り値は IK の ID。失敗したら -1
	int  AddIK(const std::wstring& name, IKSolverType type, const std::vector<std::wstring>& nodeNames);
	int  FindIK(const std::wstring& name) const;

	// 目標をワールド座標で指定する。weight: 0 = FKのまま、1 = 完全にIK
	void SetIKTarget(int ikId, const Vector3& worldPos, float weight);
	// 別のノード（IKボーンなど）の位置を目標にする（MMDのIKボーン方式）
	void SetIKTargetNode(int ikId, const std::wstring& nodeName, float weight);
	// 肘・膝が出る側の目安（TwoBone のみ）
	void SetIKPole(int ikId, const Vector3& worldPos);
	void SetIKPoleNode(int ikId, const std::wstring& nodeName);
	void ClearIKPole(int ikId);
	// linkIndex 番目の関節を蝶番にする（軸はボーンのローカル軸。角度はバインド姿勢からの値で、ラジアン）
	void SetIKHinge(int ikId, int linkIndex, const Vector3& boneLocalAxis, float minAngle, float maxAngle);
	void SetIKWeight(int ikId, float weight);
	void SetIKEnabled(int ikId, bool enabled);
	// 蝶番の現在の角度（ラジアン）。可動範囲を決めるときの確認用
	float GetIKHingeAngle(int ikId, int linkIndex) const;
	// CCD の iterations など、細かい設定が必要なとき（Animator.h の IKChain を参照）
	IKChain* GetIK(int ikId);

	// 別のFBXModelのノード（手など）に取り付ける。
	// このモデルの transform は、そのノードから見たオフセットになる
	void AttachToNode(FBXModel* parent, const std::wstring& nodeName);
	void Detach();

	void SetColor(const Vector3& _color);
	void SetColor(const Rgb& _rgb);

	void SetBlendMode(BlendState _blendState);

	void SetAlpha(float _alphaValue);

	void SetGroundShadow(bool _shadow) { groundShadow = _shadow; }

	/// <summary>
	/// ノーマルマップを有効にするかどうか
	/// </summary>
	/// <param name="_enableNormal"></param>
	void EnableToNormalMap(const bool _enableNormal) { normalMapParam.enableNormal = _enableNormal ? 1.0f : 0.0f; }
	void NormalMapStrength(const float _strength) { normalMapParam.normalStrength = _strength; }

	/// <summary>
	/// スペキュラマップを有効にするかどうか
	/// </summary>
	/// <param name="_enableSpecular"></param>
	void EnableToSpecularMap(const bool _enableSpecular) { specularParam.enableSpecular = _enableSpecular ? 1.0f : 0.0f; }
	void SpecularMapStrength(const float _strength) { specularParam.specularStrength = _strength; }
	void SpecularMapPow(const float _pow) { specularParam.specularPow = _pow; }
	void SpecularMapColor(const Rgb& _rgb) { specularParam.specularColor = Color::RGBToVector4(_rgb); }
	void SpecularMapColor(const Vector4& _rgb) { specularParam.specularColor = _rgb; }

	/// <summary>
	/// 今のノーマルマップ・スペキュラの設定を、<モデル名>.fbx.json に保存する
	/// （ImGui の「今の設定をJSONに保存」ボタンからも呼ばれる）
	/// </summary>
	/// <param name="_overwriteBroken">JSON が壊れているときに、上書きしてよいか</param>
	/// <returns>保存できたかどうか</returns>
	bool SaveSettings(bool _overwriteBroken = false);

	void EnableToBloom(const bool _enableBloom) { bloomParam.enableBloom = _enableBloom ? 1.0f : 0.0f; }
	void BloomStrength(const float _strength) { bloomParam.bloomIntensity = _strength; }

	void SetRenderingMode(RenderingMode mode)
	{
		renderingMode = mode;
	}

	// ---------------- カスタムシェーダー ----------------
	// 使い方は Shader.h を参照（2D / Texture2D / Billboard / 3D と同じ）。
	//
	//   model->Load("data/Walking.fbx");
	//   model->SetShader(Shader::Create(L"Shader/MyShader/ToonPixelShader.hlsl", "main"), CustomShaderBase::PBR);
	//   model->EnableShader(true);
	//
	// ・Load の後で登録する
	// ・_base は、シェーダーを Standard / PBR のどちらのレジスタの並びで書いたか
	// ・失敗したとき（コンパイル失敗・Load 前）は false を返し、今の設定をそのまま残す
	// ・影の描画（DrawShadow）は、カスタムシェーダーを使っていても今までと同じ
	bool SetShader(std::shared_ptr<Shader> _shader, CustomShaderBase _base = CustomShaderBase::Standard);

	void CalculateBoundingBox()override;

	// ---------------- インスタンシング ----------------
	// InstanceBatch を渡すと、このモデル1つが、バッチに登録された全インスタンスを描画する(使い方は InstanceBatch.h)
	//  ・Load の前でも後でもよい。ただし SetShader より先に呼ぶこと
	//    (カスタムシェーダーのパイプラインは、SetShader の時点の入力レイアウトで作られる)
	//  ・カスタムシェーダーの VS は、INSTANCED 版(例: GrassInstancedVertexShader.hlsl)を使うこと
	//  ・nullptr を渡すと、通常の描画に戻る
	void EnableInstancing(std::shared_ptr<InstanceBatch> _batch) override;

	bool IsTransparent() const override { return blendState != BlendState::NO_BLEND; }

	const std::vector<Mesh>& GetMeshes() const { return modelData.meshes; }
	const std::vector<Matrix>& GetBoneMatrices() const;
	Matrix GetWorldMatrix() const { return BuildWorldMatrix(); }

	void IsDissolveFadeInStart(float _speed);
	void IsDissolveFadeOutStart(float _speed);

private:

	using ConstantPtr = std::vector<std::shared_ptr<ConstBuffer>>;

	struct ConstantBufferData
	{
		ConstantPtr matrixTransform;
		ConstantPtr light;
		ConstantPtr bone;
		ConstantPtr shadow;
		ConstantPtr normalMap;
		ConstantPtr specularMap;
		ConstantPtr bloom;
		ConstantPtr heightMap;
		ConstantPtr PBRParam;
		ConstantPtr dissolveParam;

		ConstantBufferData()
		{
			matrixTransform.resize(FRAME_BUFFER_COUNT);
			light.resize(FRAME_BUFFER_COUNT);
			bone.resize(FRAME_BUFFER_COUNT);
			shadow.resize(FRAME_BUFFER_COUNT);
			specularMap.resize(FRAME_BUFFER_COUNT);
			normalMap.resize(FRAME_BUFFER_COUNT);
			bloom.resize(FRAME_BUFFER_COUNT);
			heightMap.resize(FRAME_BUFFER_COUNT);
			PBRParam.resize(FRAME_BUFFER_COUNT);
			dissolveParam.resize(FRAME_BUFFER_COUNT);
		}
	};

	/// <summary>
	/// 定数バッファの作成時に使う関数
	/// </summary>
	/// <typeparam name="T"></typeparam>
	/// <param name="_data"></param>
	/// <param name="_message"></param>
	/// <returns></returns>
	template<typename T>
	bool CreateConstantBufferData(std::shared_ptr<ConstBuffer>& _data, const std::wstring& _message)
	{
		_data = std::make_shared<ConstBuffer>(sizeof(T));
		if (!_data->IsValid())
		{
			OutputDebugStringW(_message.c_str());
			return false;
		}
		return true;
	}

	void Init();

	

	// インスタンシングの有無で変わるもの(入力レイアウトと、頂点シェーダー)
	D3D12_INPUT_LAYOUT_DESC CurrentInputLayout() const;
	const wchar_t* DefaultVsPath() const;
	const wchar_t* DefaultDepthVsPath() const;
	void RebuildPipelinesForInstancing();

	void SetPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology, std::wstring _VSfilePath, std::string _VSentryPoint, std::wstring _PSfilePath, std::string _PSentryPoint);
	void SetPBRPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology, std::wstring _VSfilePath, std::string _VSentryPoint, std::wstring _PSfilePath, std::string _PSentryPoint);

	void DrawShadow(const ShadowCamera& _camera, const ShadowMap& _shadowMap) override;
	void SetShadowPipelineState();

	// StandardDraw / PBRDraw / カスタムシェーダーの描画の共通部分。
	// _pbrBindings が true のとき、PBR 用の b7 / t4〜t6 も渡す
	// _customConstants が true のとき、カスタムシェーダー用の b8 も渡す
	void DrawMeshes(RootSignature* _rootSignature, PipelineState* _pipelineState, bool _pbrBindings, bool _customConstants = false);

	ModelData modelData;

	std::unique_ptr<Animator> animator;

	std::vector<std::unique_ptr<VertexBuffer>> vertexBuffer;
	std::shared_ptr<RootSignature> rootSignature;
	std::unique_ptr<PipelineState> pipelineState;
	std::unique_ptr<PipelineState> wireFramePipelineState;

	std::shared_ptr<RootSignature> PBRRootSignature = nullptr;
	std::unique_ptr<PipelineState> PBRPipelineState = nullptr;
	std::unique_ptr<PipelineState> PBRWireFramePipelineState = nullptr;

	// ---- カスタムシェーダー（Shader / ShaderSupport）----
	CustomShaderBase shaderBase = CustomShaderBase::PBR; // Standard / PBR のどちらのルートシグネチャで描画するか
	ShaderPipelineParams GetShaderPipelineParams() const override;

	std::vector <std::unique_ptr<IndexBuffer>> indexBuffer;

	ConstantBufferData constantBufferPtr;
	std::shared_ptr<RootSignature> shadowRootSignature;
	std::unique_ptr<PipelineState> shadowPipelineState;

	bool useIndex;

	UINT indexSize = 0u;
	UINT polygonSize = 0u;

	std::vector<Vertex>vertices;

	D3D12_PRIMITIVE_TOPOLOGY drawType;

	std::vector<TextureSRVData> materialHandles; // テクスチャ用のハンドル一覧

	void VertexMapping(const Camera3D* _camera)override;

	// 取り付けも含めた、ワールド行列
	Matrix BuildWorldMatrix() const;
	// ノードのワールド空間での姿勢（スケールなし）
	Matrix GetSocketMatrix(int nodeIndex) const;

	FBXModel* attachParent = nullptr;
	int       attachNode = -1;
	std::vector<FBXModel*> attachedChildren;     // 自分に取り付いているモデル

	Vector3 baseColor;

	bool groundShadow = false;
	DescriptorHandle* shadowMapHandle = nullptr;

	NormalMapParam normalMapParam;
	SpecularParam specularParam;
	BloomParam bloomParam;
	HeightMapParam heightMapParam;
	PBRMaterialParam PBRParam;
	DissolveParam dissolveParam;

	// ---- <モデル名>.fbx.json との受け渡し ----
	std::wstring modelFilePath;      // Load に渡されたモデルのパス
	void ApplySettings();            // JSON の内容 → normalMapParam / specularParam
	void CollectSettings();          // normalMapParam / specularParam → JSON の内容

	void ShaderParamSerializeImgui()override;

	RenderingMode renderingMode = RenderingMode::PBR;

	DescriptorHandle* GetTexDescriptorHeap(const std::wstring& _path);

	BlendState blendState = BlendState::NO_BLEND;

	enum DissolveMode
	{
		None = -1,
		FeadIn = 0,
		FeadOut = 1,
	};
	DissolveMode dissolveFedeIn = None;

	float dissolveBaseCount = 0.0f;

	void DissolveUpdate();
};
