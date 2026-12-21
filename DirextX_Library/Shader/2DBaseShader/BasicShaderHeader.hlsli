#ifndef BASIC_SHADER_HEADER
#define BASIC_SHADER_HEADER

cbuffer Transform : register(b0)
{
    float4x4 World; // ワールド行列
    float4x4 View; // ビュー行列
    float4x4 Proj; // 投影行列
    float4x4 shadow; //影行列
    Matrix lightViewProjection;
    
    float4 uvRect;
}

// ノーマルマップ用用(C++ の NormalMapParam と同じ並び)
cbuffer NormalMapParam : register(b3)
{
    float enableNormal;
    float normalStrength;
    float2 normalPad;
};

// スペキュラ用(C++ の SpecularParam と同じ並び)
cbuffer SpecularParam : register(b4)
{
    float enableSpecular;
    float specularStrength;
    float specularPow;
    float specularPad;
    
    float4 specularColor;
};

// ブルーム用(C++ の BloomParam と同じ並び)
cbuffer BloomParam : register(b5)
{
    float enableBloom;
    float bloomIntensity;
    float2 bloomPad;
};

cbuffer HeightMapParam : register(b6)
{
    float enableHeight;
    float heightStrength;
    float2 heightPad;
};

// シーン描画(マルチレンダーターゲット)のピクセルシェーダー出力
// 並びは C++ の SceneLayout(SceneLayout.h)と同じにすること
struct ScenePSOutput
{
    float4 color : SV_TARGET0; // 通常の描画結果
    float4 bloom : SV_TARGET1; // 光らせたい色(何も光らないなら 0)
};

struct VSInput
{
    float3 pos : POSITION; // 頂点座標
    float4 normal : NORMAL; // 法線
    float2 uv : TEXCOORD; // UV
    float4 tangent : TANGENT; // 接空間
    float4 color : COLOR; // 頂点色
    
#ifdef INSTANCED
    // インスタンシング用(C++ の InstanceGPUData と同じ並び。スロット1から、インスタンスごとに1回進む)
    float4 instWorld0 : INSTANCEWORLD0;
    float4 instWorld1 : INSTANCEWORLD1;
    float4 instWorld2 : INSTANCEWORLD2;
    float4 instWorld3 : INSTANCEWORLD3;
    float4 instParam : INSTANCEPARAM; // x : 地面の影フラグ / yzw : ユーザーデータ
    float4 instColor : INSTANCECOLOR; // InstanceBatch::Add の色
#endif
};

struct ModelVSInput
{
    float3 pos : POSITION; // 頂点座標
    float3 normal : NORMAL; // 法線
    float2 uv : TEXCOORD; // UV
    float4 tangent : TANGENT; // 接空間
    float4 color : COLOR; // 頂点色
    uint4 boneno : BONENO; //ボーン番号
    float4 weights : WEIGHT; //ボーン番号
#ifdef INSTANCED
    // インスタンシング用(C++ の InstanceGPUData と同じ並び。スロット1から、インスタンスごとに1回進む)
    float4 instWorld0 : INSTANCEWORLD0;
    float4 instWorld1 : INSTANCEWORLD1;
    float4 instWorld2 : INSTANCEWORLD2;
    float4 instWorld3 : INSTANCEWORLD3;
    float4 instParam : INSTANCEPARAM; // x : 地面の影フラグ / yzw : ユーザーデータ
#endif
};

// ============================================================================
//  インスタンシング対応のヘルパー
//    頂点シェーダーのファイルの先頭で #define INSTANCED してから include すると、インスタンス用の入力が有効になる
//
//    ResolveWorld(input)             : そのインスタンスのワールド行列
//    ResolveShadowNo(input, instNo)  : 1 なら地面の影(影の行列を掛ける)。VSOutput.instNo にもこれを入れる
//    ResolveUserData(input)          : InstanceBatch::Add の userData(INSTANCED でないときは 0)
// ============================================================================
#ifdef INSTANCED
float4x4 ResolveWorld(ModelVSInput i)
{
    // C++ の XMMATRIX(行ベクトル規約)をそのまま渡しているので、転置して mul(W, v) の形にそろえる
    return transpose(float4x4(i.instWorld0, i.instWorld1, i.instWorld2, i.instWorld3));
}

uint ResolveShadowNo(ModelVSInput i, uint instNo)
{
    return (i.instParam.x > 0.5f) ? 1u : 0u;
}

float3 ResolveUserData(ModelVSInput i)
{
    return i.instParam.yzw;
}
#else
float4x4 ResolveWorld(ModelVSInput i)
{
    return World;
}

uint ResolveShadowNo(ModelVSInput i, uint instNo)
{
    return instNo;
}

float3 ResolveUserData(ModelVSInput i)
{
    return float3(0.0f, 0.0f, 0.0f);
}
#endif

#ifdef INSTANCED
float4x4 ResolveWorld_NoModel(VSInput i)
{
    // C++ の XMMATRIX(行ベクトル規約)をそのまま渡しているので、転置して mul(W, v) の形にそろえる
    return transpose(float4x4(i.instWorld0, i.instWorld1, i.instWorld2, i.instWorld3));
}

uint ResolveShadowNo_NoModel(VSInput i, uint instNo)
{
    return (i.instParam.x > 0.5f) ? 1u : 0u;
}

float3 ResolveUserData_NoModel(VSInput i)
{
    return i.instParam.yzw;
}
#else
float4x4 ResolveWorld_NoModel(VSInput i)
{
    return World;
}

uint ResolveShadowNo_NoModel(VSInput i, uint instNo)
{
    return instNo;
}

float3 ResolveUserData_NoModel(VSInput i)
{
    return float3(0.0f, 0.0f, 0.0f);
}
#endif

struct VSOutput
{
    float4 svpos : SV_POSITION; // 変換された座標
    float4 color : COLOR; // 変換された色
    float2 uv : TEXCOORD; //uv座標
    float3 worldTangent : TANGENT; //接空間
    float3 worldBinormal : BINORMAL; //
    float4 normal : NORMAL; // 法線
    uint instNo : SV_InstanceID;//インスタンシング番号
    float4 shadowPosition : TEXCOORD1;
    float4 worldPosition : TEXCOORD2;
};

static const float4x4 DITHER_MATRIX =
{
    0.0 / 16.0, 8.0 / 16.0, 2.0 / 16.0, 10.0 / 16.0,
   12.0 / 16.0, 4.0 / 16.0, 14.0 / 16.0, 6.0 / 16.0,
    3.0 / 16.0, 11.0 / 16.0, 1.0 / 16.0, 9.0 / 16.0,
   15.0 / 16.0, 7.0 / 16.0, 13.0 / 16.0, 5.0 / 16.0
};


#endif