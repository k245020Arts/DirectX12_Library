#pragma once
#include <memory>
#include <string>
#include <type_traits>
#include <vector>
#include "../ShaderStruct/ShaderStruct.h"
#include "../ConstBuffer/ConstBuffer.h"

class PipelineState;

// ============================================================================
//  Shader : カスタムシェーダー
//
//  通常のシェーダー以外で、形状を描画したいときに使う。
//  1つの Shader を、どの形状（2D / Texture2D / Billboard / 3D / FBXModel）にも渡せる。
//
//    auto shader = Shader::Create(L"Shader/MyShader/ToonPixelShader.hlsl", "main"); // PS だけ指定
//    box->SetShader(shader);          // 登録（ここでパイプラインが作られる）
//    box->EnableShader(true);         // 使う（登録しただけでは使われない）
//    box->EnableShader(false);        // 通常のシェーダーに戻す
//
//  【頂点シェーダー】 省略すると、その形状の通常の頂点シェーダーを使う。
//  【定数バッファ】 自分の構造体を HLSL の register(b8) に渡せる。
//
//    struct ToonParam { Vector3 shadeColor; float threshold; };
//    shader->CreateConstantBuffer<ToonParam>({ Vector3(0.2f, 0.2f, 0.4f), 0.5f });
//    shader->SetConstant(toonParam);   // 毎フレーム呼んでよい
//
//    cbuffer ToonParam : register(b8) { float3 shadeColor; float threshold; };
//
//  【形状ごとの違い】 レジスタの並びは、その形状の通常のシェーダーと同じ。b8 だけが全形状で共通。
//    2D (Box2D, Cicle2D, Line2D, Pixel, Star2D, Triangle) : b0 変換行列
//    Texture2D / Billboard                                 : b0 変換行列, t0 テクスチャ
//    3D (Box3D, Sphere3D, Capsule, Cylinder, Line3D,
//        Triangle3D, TriangularPrism)                       : b0 変換行列, t0 テクスチャ, b1 ライト, t1 シャドウマップ
//    FBXModel                                               : FBXModelPixelShader.hlsl / PBRPixelShader.hlsl と同じ
//    ※ 3D / FBXModel は、通常のシェーダーと同じく SV_TARGET0(Color) と SV_TARGET1(Bloom) を出力すること
//
//  【注意】
//   ・Shader の定数バッファは、その Shader を使う全ての形状で共有される。形状ごとに値を変えたいときは、
//     Shader を別々に作る
//   ・b8 を読むシェーダーは、必ず CreateConstantBuffer を呼んだ Shader にだけ書くこと
//     （作らないまま読むと、デバッグレイヤーが「ルートパラメーター未設定」を出す）
//   ・ワイヤーフレーム表示（SetFill(false)）のときは、通常のシェーダーで描画する
//   ・影の描画（DrawShadow）は、カスタムシェーダーを使っていても今までと同じ
// ============================================================================

// シェーダーのファイルとエントリーポイント
struct ShaderDesc
{
	std::wstring vsFilePath;                // 空なら、その形状の通常の頂点シェーダーを使う
	std::string  vsEntryPoint = "main";
	std::wstring psFilePath;                // 必須
	std::string  psEntryPoint = "main";
};

class Shader
{
public:
	explicit Shader(const ShaderDesc& _desc) : desc(_desc) {}

	// PS だけ指定（VS は、形状ごとの通常のものを使う）
	static std::shared_ptr<Shader> Create(const std::wstring& _psFilePath, const std::string& _psEntryPoint = "main");
	// VS と PS を指定
	static std::shared_ptr<Shader> Create(const std::wstring& _vsFilePath, const std::string& _vsEntryPoint,
		const std::wstring& _psFilePath, const std::string& _psEntryPoint);
	static std::shared_ptr<Shader> Create(const ShaderDesc& _desc);

	const ShaderDesc& GetDesc() const { return desc; }

	// このシェーダーを「使えるか」の全体スイッチ。false にすると、これを登録している全ての形状が通常のシェーダーに戻る
	// （登録や各形状の EnableShader の設定は、そのまま残る）
	void SetEnabled(bool _enabled) { enabled = _enabled; }
	bool IsEnabled() const { return enabled; }

	// ---- 定数バッファ（HLSL では register(b8)）----
	// 型 T を変えて作り直すと、前のバッファは破棄される
	template<typename T>
	bool CreateConstantBuffer(const T& _initial = T{})
	{
		static_assert(std::is_trivially_copyable<T>::value, "定数バッファに使う型は、単純な値だけで作ること");

		std::vector<std::shared_ptr<ConstBuffer>> buffers(FRAME_BUFFER_COUNT);
		for (auto& cb : buffers)
		{
			cb = std::make_shared<ConstBuffer>(sizeof(T));
			if (!cb->IsValid())
			{
				OutputDebugStringW(L"Shader: 定数バッファの生成に失敗\n");
				return false; // 今までのバッファはそのまま残す
			}
			*cb->GetPtr<T>() = _initial;
		}

		constant = std::move(buffers);
		constantSize = sizeof(T);
		return true;
	}

	// 値を更新する。全フレーム分に書くので、描画中のフレームとぶつからない。
	// CreateConstantBuffer で作った型と、サイズが違う型を渡すと失敗する（false）
	template<typename T>
	bool SetConstant(const T& _value)
	{
		static_assert(std::is_trivially_copyable<T>::value, "定数バッファに使う型は、単純な値だけで作ること");

		if (constant.empty() || sizeof(T) != constantSize)
		{
			OutputDebugStringW(L"Shader::SetConstant: バッファが未作成か、型のサイズが違います\n");
			return false;
		}
		for (auto& cb : constant)
		{
			*cb->GetPtr<T>() = _value;
		}
		return true;
	}

	void ClearConstantBuffer()
	{
		constant.clear();
		constantSize = 0;
	}

	bool HasConstantBuffer() const { return !constant.empty(); }

	// 描画側が使う。バッファが無いときは 0
	D3D12_GPU_VIRTUAL_ADDRESS GetConstantAddress(UINT _frameIndex) const
	{
		if (_frameIndex >= constant.size() || !constant[_frameIndex]) { return 0; }
		return constant[_frameIndex]->GetAddress();
	}

private:
	ShaderDesc desc;
	bool enabled = true;
	std::vector<std::shared_ptr<ConstBuffer>> constant;
	size_t constantSize = 0;
};

// 形状が、Shader のパイプラインを作るために教える情報
struct ShaderPipelineParams
{
	ID3D12RootSignature* rootSignature = nullptr;          // その形状が描画で使うルートシグネチャ（未作成なら nullptr）
	D3D12_INPUT_LAYOUT_DESC inputLayout = {};
	D3D12_PRIMITIVE_TOPOLOGY_TYPE topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	D3D12_FILL_MODE fillMode = D3D12_FILL_MODE_SOLID;
	const DXGI_FORMAT* renderTargetFormats = nullptr;      // nullptr なら描画先は1枚（通常のシェーダーと同じ設定にそろえる）
	UINT renderTargetCount = 0;
	bool extraTargetOutput = false;                        // 2枚目以降のターゲット(Bloom)へ書き込むか
	UINT constantRootIndex = 0;                            // b8 のルートパラメーター番号
	const wchar_t* defaultVsPath = L"";                    // Shader に VS が無いときに使う頂点シェーダー
	const char* defaultVsEntry = "";
};

// ============================================================================
//  ShaderSupport : Shader を使える形状が継承する（Polygon2D / Polygon3D / Texture2D / Billboard / FBXModel）
// ============================================================================
class ShaderSupport
{
public:
	// Shader を登録する。ここでパイプラインを作る。
	// 失敗したとき（シェーダーのコンパイル失敗・Load 前など）は false を返し、今の設定をそのまま残す。
	// nullptr を渡すと ClearShader と同じ
	bool SetShader(std::shared_ptr<Shader> _shader);

	// 登録を破棄して、通常のシェーダーに戻す
	void ClearShader();

	// この形状で Shader を使うか。登録されていないとき true にはできない（false を返す）
	bool EnableShader(bool _enable);

	bool HasShader() const { return shaderPipeline != nullptr; }
	// この形状の EnableShader の設定（Shader 側の SetEnabled は見ない）
	bool GetShaderEnable() const { return shaderEnabled; }
	// 今、Shader で描画しているか（登録済み かつ この形状が ON かつ Shader 側も ON）
	bool IsShaderEnabled() const;
	std::shared_ptr<Shader> GetShader() const { return shader; }

protected:
	ShaderSupport();
	~ShaderSupport();

	// 形状ごとに、パイプラインを作るための情報を返す
	virtual ShaderPipelineParams GetShaderPipelineParams() const = 0;

	// 描画で使うパイプライン。Shader が有効ならそれ、そうでなければ _normal
	ID3D12PipelineState* ResolveShaderPipeline(PipelineState* _normal) const;
	// Shader が有効なときだけ、そのパイプライン（無効なら nullptr）
	PipelineState* GetActiveShaderPipeline() const;
	// Shader が有効で、定数バッファがあるときだけ b8 を渡す。ルートシグネチャをセットした後に呼ぶこと
	void BindShaderConstants(ID3D12GraphicsCommandList* _commandList, UINT _frameIndex) const;
	// 形状の SetBlendMode から呼ぶ
	void ApplyShaderBlendMode(BlendState _state);

private:
	std::shared_ptr<Shader> shader;
	std::unique_ptr<PipelineState> shaderPipeline;
	UINT shaderConstantRootIndex = 0;
	bool shaderEnabled = false;
	BlendState shaderBlend = BlendState::NO_BLEND;

	ShaderSupport(const ShaderSupport&) = delete;
	ShaderSupport& operator=(const ShaderSupport&) = delete;
};
