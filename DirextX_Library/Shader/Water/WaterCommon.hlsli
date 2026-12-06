#ifndef WATER_COMMON
#define WATER_COMMON

// ============================================================================
//  水のシェーダーの共通部分(頂点シェーダーとピクセルシェーダーの両方から include する)
//
//  b8 の変数は、Shader::SetFloat("名前", 値) などで渡せる。初期値は、ここに書いたもの。
//  頂点シェーダーとピクセルシェーダーで、必ず同じ定義にすること(このファイルを include すれば同じになる)
//
//  長さの単位は、ワールド座標の単位(waveLength / waveHeight は、シーンの大きさに合わせて変える)
// ============================================================================
cbuffer WaterParam : register(b8)
{
    float waterTime = 0.0f;         // 経過時間(毎フレーム C++ から渡す)
    float waveHeight = 12.0f;       // 波の高さ(振幅)
    float waveSpeed = 1.0f;         // 波の速さ
    float waveLength = 300.0f;      // 一番大きな波の波長

    float3 shallowColor = float3(0.20f, 0.70f, 0.75f); // 浅いところ・真上から見たときの水の色
    float fresnelPower = 5.0f;      // 大きいほど、斜めから見たときだけ反射する

    float3 deepColor = float3(0.02f, 0.18f, 0.35f);    // 深いところ・斜めから見たときの水の色
    float specularPower = 256.0f;   // ハイライトの鋭さ

    float3 skyColor = float3(0.45f, 0.65f, 0.95f);     // 水面に映る空の色
    float waterSpecularStrength = 1.5f;  // ハイライトの強さ

    float rippleScale = 0.02f;      // 細かいさざ波の細かさ(大きいほど細かい)
    float rippleStrength = 0.15f;   // 細かいさざ波の強さ
    float foamAmount = 0.25f;       // 波の先端の白い泡の量(0 で泡なし)
    float opacity = 0.75f;          // 真上から見たときの不透明度

    float reflectionStrength = 1.0f; // 空の反射の強さ
    float3 waterPad;
};

// 波の設定(4つの波を足す)。向きは正規化済み。
//   長さ : waveLength に掛ける倍率 / 振幅 : 合計が約1になるようにしてある / 速さ : waveSpeed に掛ける倍率
static const float2 WAVE_DIR[4] = { float2(1.0f, 0.0f), float2(0.7071f, 0.7071f), float2(-0.3162f, 0.9487f), float2(0.8944f, -0.4472f) };
static const float WAVE_LEN[4] = { 1.0f, 0.6f, 0.35f, 0.2f };
static const float WAVE_AMP[4] = { 0.49f, 0.29f, 0.15f, 0.07f };
static const float WAVE_SPD[4] = { 1.0f, 1.3f, 1.7f, 2.2f };

// 水平位置 p での、波の高さ h と、高さの傾き grad(x 方向, z 方向)。
// 法線は normalize(float3(-grad.x, 1, -grad.y))
void EvalWaves(float2 p, out float h, out float2 grad)
{
    h = 0.0f;
    grad = float2(0.0f, 0.0f);

    [unroll]
    for (int i = 0; i < 4; ++i)
    {
        float k = 6.2831853f / (waveLength * WAVE_LEN[i]);
        float phase = k * dot(WAVE_DIR[i], p) + waterTime * waveSpeed * WAVE_SPD[i];
        float a = waveHeight * WAVE_AMP[i];

        h += a * sin(phase);
        grad += WAVE_DIR[i] * (a * k * cos(phase));
    }
}

#endif
