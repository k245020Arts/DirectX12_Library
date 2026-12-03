#pragma once
#include <memory>
#include <string>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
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
//  【定数バッファ】 HLSL の register(b8) の cbuffer を、変数の名前で渡せる。C++側の構造体は要らない。
//
//    // HLSL（PS。VS でも使うなら、VS にも同じ定義を書く）
//    cbuffer Param : register(b8) { float dissolve; float3 edgeColor; bool useNoise; };
//
//    // C++（Shader::Create の時点で b8 を読み取り、そのサイズで定数バッファを自動で作る）
//    shader->SetFloat("dissolve", 0.5f);
//    shader->SetFloat3("edgeColor", 1.0f, 0.5f, 0.0f);
//    shader->SetBool("useNoise", true);
//    shader->DrawImgui("Dissolve");   // 自分の ImGui ウィンドウの中で呼ぶと、スライダーなどを自動で出す
// 
//   構造体で渡したいときは、従来どおり CreateConstantBuffer<T> / SetConstant<T> も使える
//   （この場合、名前指定は使えなくなる）
//	  struct ConstantBuffer{ int test; float test2; };
//	  ConstantBuffer constatnBuffer = ConstantBuffer();
//	  shader->CreateConstantBuffer<ConstantBuffer>();
//	  shader->SetConstantBuffer<T>(constantBuffer);
//
//   ・パディングを気にしなくてよい（位置はシェーダーから読み取る）
//   ・名前や型が合わないときは false を返し、Output ウィンドウに（1回だけ）理由を出す
//   ・使えるのは float / int / uint / bool と、そのベクトル。配列・構造体・行列は SetRaw で直接書く
//   ・HLSL で使っていない変数は、ImGui に出さない
//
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

// b8 の cbuffer にある変数の型
enum class ShaderVarType
{
	Float,
	Int,
	UInt,
	Bool,
	Unsupported // 配列・構造体など。SetRaw でだけ書ける
};

// b8 の cbuffer の変数1つぶんの情報（シェーダーから読み取ったもの）
struct ShaderVariable
{
	std::string name;
	UINT offset = 0;                        // cbuffer の中の位置（バイト）
	UINT size = 0;
	ShaderVarType type = ShaderVarType::Unsupported;
	UINT rows = 0;                          // float は 1x1、float3 は 1x3、float4x4 は 4x4
	UINT columns = 0;
	bool used = false;                      // シェーダーの中で実際に使われているか
	bool hasRange = false;                  // ImGui のスライダーの範囲（SetRange で指定）
	float rangeMin = 0.0f;
	float rangeMax = 1.0f;
};

class Shader
{
public:
	// ここで PS（と、指定があれば VS）をコンパイルして、b8 の cbuffer の中身を読み取る。
	// b8 があれば、そのサイズで定数バッファも自動で作る（Engine の初期化の後に呼ぶこと）
	explicit Shader(const ShaderDesc& _desc);

	// PS だけ指定（VS は、形状ごとの通常のものを使う）
	static std::shared_ptr<Shader> Create(const std::wstring& _psFilePath, const std::string& _psEntryPoint = "main");
	// VS と PS を指定
	static std::shared_ptr<Shader> Create(const std::wstring& _vsFilePath, const std::string& _vsEntryPoint,
		const std::wstring& _psFilePath, const std::string& _psEntryPoint);
	static std::shared_ptr<Shader> Create(const ShaderDesc& _desc);

	const ShaderDesc& GetDesc() const { return desc; }

	// PS のコンパイルに成功したか（失敗したときは、Output ウィンドウにエラー内容が出る）
	bool IsValid() const { return valid; }

	// このシェーダーを「使えるか」の全体スイッチ。false にすると、これを登録している全ての形状が通常のシェーダーに戻る
	// （登録や各形状の EnableShader の設定は、そのまま残る）
	void SetEnabled(bool _enabled) { enabled = _enabled; }
	bool IsEnabled() const { return enabled; }

	// ---- b8 の変数を、名前で渡す ----
	// 成功したら true。名前がない・型が合わないときは false（Output ウィンドウに1回だけ理由を出す）
	bool SetFloat(const std::string& _name, float _v);
	bool SetFloat2(const std::string& _name, float _x, float _y);
	bool SetFloat3(const std::string& _name, float _x, float _y, float _z);
	bool SetFloat4(const std::string& _name, float _x, float _y, float _z, float _w);
	bool SetInt(const std::string& _name, int _v);
	bool SetUInt(const std::string& _name, unsigned int _v);
	bool SetBool(const std::string& _name, bool _v);

	// x / y / z / w を持つ型（Vector3 や XMFLOAT3 など）をそのまま渡せる
	template<typename V> bool SetFloat2(const std::string& _name, const V& _v) { return SetFloat2(_name, _v.x, _v.y); }
	template<typename V> bool SetFloat3(const std::string& _name, const V& _v) { return SetFloat3(_name, _v.x, _v.y, _v.z); }
	template<typename V> bool SetFloat4(const std::string& _name, const V& _v) { return SetFloat4(_name, _v.x, _v.y, _v.z, _v.w); }

	// 配列・構造体・行列など、上で書けないものを、バイト列で直接書く（変数のサイズ以内）
	bool SetRaw(const std::string& _name, const void* _data, size_t _size);

	// 今の値を読む（SetXxx で書いた値、または HLSL に書いた初期値）
	bool GetFloat(const std::string& _name, float& _out) const;
	bool GetFloats(const std::string& _name, float* _out, UINT _count) const; // float2 / 3 / 4 用
	bool GetInt(const std::string& _name, int& _out) const;
	bool GetBool(const std::string& _name, bool& _out) const;

	bool HasVariable(const std::string& _name) const { return nameToIndex.count(_name) != 0; }
	const std::vector<ShaderVariable>& GetVariables() const { return variables; }

	// DrawImgui のスライダーの範囲（float / int の変数）。指定しないと、float はドラッグ操作になる
	void SetRange(const std::string& _name, float _min, float _max);

	// 自分の ImGui ウィンドウ（ImGui::Begin と End の間）の中で呼ぶ。b8 の変数を、型に合わせた部品で出す。
	// 名前に "color" を含む float3 / float4 は、カラーピッカーになる
	void DrawImgui(const char* _label = nullptr);

	// ---- 構造体で渡す（名前指定を使わない場合）----
	// 型 T を変えて作り直すと、前のバッファは破棄され、名前指定は使えなくなる
	template<typename T>
	bool CreateConstantBuffer(const T& _initial = T{})
	{
		static_assert(std::is_trivially_copyable<T>::value, "定数バッファに使う型は、単純な値だけで作ること");

		if (!AllocateConstantBuffer(sizeof(T), &_initial, sizeof(T)))
		{
			return false; // 今までのバッファはそのまま残す
		}
		variables.clear();
		nameToIndex.clear();
		return true;
	}

	// 値を更新する。全フレーム分に書くので、描画中のフレームとぶつからない。
	// バッファの先頭から sizeof(T) バイトを書く。バッファより大きい型を渡すと失敗する（false）
	template<typename T>
	bool SetConstant(const T& _value)
	{
		static_assert(std::is_trivially_copyable<T>::value, "定数バッファに使う型は、単純な値だけで作ること");

		if (constant.empty() || sizeof(T) > constantSize)
		{
			OutputDebugStringW(L"Shader::SetConstant: バッファが未作成か、型が大きすぎます\n");
			return false;
		}
		WriteBytes(0, &_value, sizeof(T));
		return true;
	}

	void ClearConstantBuffer()
	{
		constant.clear();
		constantSize = 0;
		shadow.clear();
		variables.clear();
		nameToIndex.clear();
	}

	bool HasConstantBuffer() const { return !constant.empty(); }

	// 描画側が使う。バッファが無いときは 0
	D3D12_GPU_VIRTUAL_ADDRESS GetConstantAddress(UINT _frameIndex) const
	{
		if (_frameIndex >= constant.size() || !constant[_frameIndex]) { return 0; }
		return constant[_frameIndex]->GetAddress();
	}

private:
	void Reflect();
	bool AllocateConstantBuffer(size_t _size, const void* _initial, size_t _initialSize);
	void WriteBytes(UINT _offset, const void* _data, size_t _size);
	const ShaderVariable* Find(const std::string& _name) const;
	bool SetNumeric(const std::string& _name, ShaderVarType _type, UINT _columns, const void* _data);
	bool GetNumeric(const std::string& _name, ShaderVarType _type, UINT _columns, void* _out) const;
	void WarnOnce(const std::string& _name, const wchar_t* _message) const;

	ShaderDesc desc;
	bool valid = false;
	bool enabled = true;
	std::vector<std::shared_ptr<ConstBuffer>> constant;
	size_t constantSize = 0;
	std::vector<uint8_t> shadow;                          // 今の値の写し（GetXxx と ImGui 用）
	std::vector<ShaderVariable> variables;
	std::unordered_map<std::string, size_t> nameToIndex;
	mutable std::unordered_set<std::string> warned;       // 同じ警告を何度も出さないため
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
//  ShaderSupport : Object2D / Object3D の基底。Shader を使える形状が GetShaderPipelineParams を override する
//                  （Polygon2D / Polygon3D / Texture2D / Billboard / FBXModel）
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

	// 形状ごとに、パイプラインを作るための情報を返す。
	// Shader に対応する形状は override する。しない形状は rootSignature が nullptr のままなので、SetShader は false を返す
	virtual ShaderPipelineParams GetShaderPipelineParams() const { return ShaderPipelineParams(); }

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
