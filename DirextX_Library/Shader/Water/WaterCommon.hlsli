#ifndef WATER_COMMON
#define WATER_COMMON

// ============================================================================
//  水のシェーダーの共通部分
//  長さの単位は、ワールド座標の単位(waveLength / waveHeight は、シーンの大きさに合わせて変える)
// ============================================================================
cbuffer WaterParam : register(b8)
{
    float waterTime = 0.0f;                             // 経過時間(毎フレーム C++ から渡す)
    float waveHeight = 12.0f;                           // 波の高さ(振幅)
    float waveSpeed = 1.0f;                             // 波の速さ
    float waveLength = 300.0f;                          // 一番大きな波の波長

    float3 shallowColor = float3(0.20f, 0.70f, 0.75f);  // 浅いところ・真上から見たときの水の色
    float fresnelPower = 5.0f;                          // 大きいほど、斜めから見たときだけ反射する

    float3 deepColor = float3(0.02f, 0.18f, 0.35f);     // 深いところ・斜めから見たときの水の色
    float specularPower = 256.0f;                       // ハイライトの鋭さ

    float3 skyColor = float3(0.45f, 0.65f, 0.95f);      // 水面に映る空の色
    float glintStrength = 1.5f;                         // ハイライトの強さ

    float rippleScale = 0.02f;                          // 細かいさざ波の細かさ(大きいほど細かい)
    float rippleStrength = 0.15f;                       // 細かいさざ波の強さ
    float foamAmount = 0.25f;                           // 波の先端の白い泡の量(0 で泡なし)
    float opacity = 0.75f;                              // 真上から見たときの不透明度

    float reflectionStrength = 1.0f;                     // 空の反射の強さ
    float3 waterPad;
    
    // ---- 水しぶき(プレイヤーなどが水に触れたところ) ----
    // splashes[i] = (x, z, 開始時刻(waterTime), 強さ 0〜1)。強さが 0 のものは使われない。C++ の RiverSplash が書く
    float4 splashes[8];

    float splashSpeed = 90.0f; // 波紋が広がる速さ
    float splashRingLength = 40.0f; // 波紋の波長
    float splashHeight = 6.0f; // 波紋の高さ
    float splashCrown = 14.0f; // 中心の盛り上がりの高さ

    float splashCrownRadius = 25.0f; // 中心の盛り上がりの半径
    float splashLife = 2.0f; // 水しぶきが残る時間(秒)
    float splashDecay = 1.6f; // 波紋が弱まる速さ
    float splashFoamScale = 1.0f; // 水しぶきの泡の量
};

// 波の設定(4つの波を足す)
// 長さ : waveLength に掛ける倍率 / 振幅 : 合計を1にする / 速さ : waveSpeed に掛ける倍率
static const float2 WAVE_DIR[4] = { float2(1.0f, 0.0f), float2(0.7071f, 0.7071f), float2(-0.3162f, 0.9487f), float2(0.8944f, -0.4472f) };
static const float WAVE_LEN[4] = { 1.0f, 0.6f, 0.35f, 0.2f };
static const float WAVE_AMP[4] = { 0.49f, 0.29f, 0.15f, 0.07f };
static const float WAVE_SPD[4] = { 1.0f, 1.3f, 1.7f, 2.2f };

//高さや法線の計算に必要な、高さと傾きを返す
void EvalWaves(float2 p, out float height, out float2 grad)
{
    height = 0.0f;
    grad = float2(0.0f, 0.0f);
    const float M_PI_2 = 6.2831853f;
    [unroll]
    for (int i = 0; i < 4; ++i)
    {
        float k = M_PI_2 / (waveLength * WAVE_LEN[i]);
        float phase = k * dot(WAVE_DIR[i], p) + waterTime * waveSpeed * WAVE_SPD[i];
        float a = waveHeight * WAVE_AMP[i];

        height += a * sin(phase);
        grad += WAVE_DIR[i] * (a * k * cos(phase));
    }
}

#endif
