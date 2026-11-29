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

// カスタムシェーダーが「どちらのルートシグネチャ（レジスタの並び）」で書かれているか
//  Standard : FBXModelPixelShader.hlsl と同じ並び（b0〜b6, t0〜t3 など）
//  PBR      : PBRPixelShader.hlsl と同じ並び（Standard に加えて b7, t4〜t6 が使える）
enum class CustomShaderBase
{
	Standard,
	PBR
};

// FBXModel に登録するカスタムシェーダーの指定
struct CustomShaderDesc
{
	std::wstring vsFilePath = L"Shader/FBXModelShader/FBXModelVertexShader.hlsl";
	std::string  vsEntryPoint = "BasicVS_FBX";
	std::wstring psFilePath;
	std::string  psEntryPoint = "main";
	CustomShaderBase base = CustomShaderBase::PBR;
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
	// 通常の FBXModelShader（Standard / PBR）以外のシェーダーで、このモデルを描画できるようにする。
	//
	//  1. Load の後で SetCustomShader() に、シェーダーのファイルとエントリーポイントを渡して登録する
	//  2. EnableCustomShader(true) で「カスタムシェーダーを使う」に切り替える
	// 戻り値: 登録できたかどうか。失敗したときは、前に登録していたものがそのまま残る
	bool SetCustomShader(const CustomShaderDesc& _desc);
	bool SetCustomShader(const std::wstring& _psFilePath, const std::string& _psEntryPoint, CustomShaderBase _base = CustomShaderBase::PBR);

	// 登録したカスタムシェーダーを破棄して、通常のシェーダーに戻す
	void ClearCustomShader();

	// カスタムシェーダーを使うかどうか。登録されていないときは true にできない（戻り値 false）
	bool EnableCustomShader(bool _enable);

	// ---- カスタムシェーダー用の定数バッファ（HLSL では register(b8)）----
	// 登録したカスタムシェーダーに、自分の構造体をそのまま渡せる。
	//
	//   struct ToonParam { Vector3 shadeColor; float threshold; };   // HLSL の cbuffer と並びをそろえる（16バイト境界に注意）
	//   model->CreateCustomConstantBuffer<ToonParam>({ Vector3(0.2f, 0.2f, 0.4f), 0.5f });
	//   model->SetCustomConstant(toonParam);                         // 毎フレーム呼んでよい
	//
	//   cbuffer ToonParam : register(b8) { float3 shadeColor; float threshold; };
	//
	// ・カスタムシェーダーを使っている間だけ b8 に渡される（通常のシェーダーには渡さない）
	// ・b8 を読むシェーダーは、必ず CreateCustomConstantBuffer を呼んだモデルにだけ登録すること
	//   （作らないまま読むと、デバッグレイヤーが「ルートパラメーター未設定」を出す）
	// ・定数バッファは1つだけ。複数の値が必要なら、1つの構造体にまとめる
	// ・型 T を変えて作り直すと、前のバッファは破棄される
	template<typename T>
	bool CreateCustomConstantBuffer(const T& _initial = T{})
	{
		static_assert(std::is_trivially_copyable<T>::value, "定数バッファに使う型は、単純な値だけで作ること");

		std::vector<std::shared_ptr<ConstBuffer>> buffers(FRAME_BUFFER_COUNT);
		for (auto& cb : buffers)
		{
			cb = std::make_shared<ConstBuffer>(sizeof(T));
			if (!cb->IsValid())
			{
				OutputDebugStringW(L"カスタムシェーダー用定数バッファの生成に失敗\n");
				return false; // 今までのバッファはそのまま残す
			}
			*cb->GetPtr<T>() = _initial;
		}

		customConstant = std::move(buffers);
		customConstantSize = sizeof(T);
		return true;
	}

	// 値を更新する。全フレーム分に書くので、描画中のフレームとぶつからない。
	// CreateCustomConstantBuffer で作った型と、違う型を渡すと失敗する（false）
	template<typename T>
	bool SetCustomConstant(const T& _value)
	{
		static_assert(std::is_trivially_copyable<T>::value, "定数バッファに使う型は、単純な値だけで作ること");

		if (customConstant.empty() || sizeof(T) != customConstantSize)
		{
			OutputDebugStringW(L"SetCustomConstant: バッファが未作成か、型のサイズが違います\n");
			return false;
		}
		for (auto& cb : customConstant)
		{
			*cb->GetPtr<T>() = _value;
		}
		return true;
	}

	void ClearCustomConstantBuffer()
	{
		customConstant.clear();
		customConstantSize = 0;
	}

	bool HasCustomConstantBuffer() const { return !customConstant.empty(); }

	// 登録済みか
	bool HasCustomShader() const { return customPipelineState != nullptr; }
	// 今、カスタムシェーダーで描画しているか（登録済み かつ ON）
	bool IsCustomShaderEnabled() const { return useCustomShader && HasCustomShader(); }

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

	// ---- カスタムシェーダー ----
	CustomShaderDesc customShaderDesc;                           // 登録した内容（ImGui 表示用）
	std::shared_ptr<RootSignature> customRootSignature = nullptr; // base に合わせて Standard か PBR のものを共有する
	std::unique_ptr<PipelineState> customPipelineState = nullptr;
	bool useCustomShader = false;                                // 使うかどうか（既定は OFF）
	std::vector<std::shared_ptr<ConstBuffer>> customConstant;    // カスタムシェーダー用の定数バッファ（フレームごとに1つ）
	size_t customConstantSize = 0;                               // その型のサイズ（SetCustomConstant の型チェック用）

	std::vector <std::unique_ptr<IndexBuffer>> indexBuffer;

	ConstantBufferData constantBufferPtr;
	std::shared_ptr<RootSignature> shadowRootSignature;
	std::unique_ptr<PipelineState> shadowPipelineState;

	bool useIndex;

	UINT indexSize;
	UINT polygonSize;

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
	BlendState currentBlendState = BlendState::NO_BLEND; // SetBlendMode で最後に選ばれたブレンド（カスタムシェーダーにも引き継ぐ）
	DescriptorHandle* shadowMapHandle = nullptr;

	NormalMapParam normalMapParam;
	SpecularParam specularParam;
	BloomParam bloomParam;
	HeightMapParam heightMapParam;
	PBRMaterialParam PBRParam;

	// ---- <モデル名>.fbx.json との受け渡し ----
	std::wstring modelFilePath;      // Load に渡されたモデルのパス
	void ApplySettings();            // JSON の内容 → normalMapParam / specularParam
	void CollectSettings();          // normalMapParam / specularParam → JSON の内容

	void ShaderParamSerializeImgui()override;

	RenderingMode renderingMode = RenderingMode::PBR;

	DescriptorHandle* GetTexDescriptorHeap(const std::wstring& _path);
};
