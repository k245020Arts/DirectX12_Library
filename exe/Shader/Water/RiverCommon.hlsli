#ifndef RIVER_COMMON
#define RIVER_COMMON

// ============================================================================
//  川のシェーダーの共通部分(頂点シェーダーとピクセルシェーダーの両方から include する)
// ============================================================================
cbuffer RiverParam : register(b8)
{
    float riverTime = 0.0f;                                     // 経過時間(毎フレーム C++ から渡す)
    float flowAngle = 0.0f;                                     // 流れる向き(度)。0 = +X 方向、90 = +Z 方向
    float flowSpeed = 60.0f;                                    // 流れる速さ(1秒に進むワールド距離)
    float waveHeight = 4.0f;                                    // 波の高さ(川は小さめ)

    float waveLength = 120.0f;                                  // 一番大きな波の波長
    float streakStretch = 5.0f;                                 // さざ波・泡を、流れの向きに伸ばす倍率(大きいほど長い筋)
    float rippleScale = 0.03f;                                  // さざ波の細かさ(大きいほど細かい)
    float rippleStrength = 0.2f;                                // さざ波の強さ

    float3 shallowColor = float3(0.30f, 0.55f, 0.45f);          // 浅いところ・真上から見たときの色
    float fresnelPower = 5.0f;                                  // 大きいほど、斜めから見たときだけ反射する

    float3 deepColor = float3(0.05f, 0.22f, 0.25f);             // 深いところ・斜めから見たときの色
    float specularPower = 200.0f;                               // ハイライトの鋭さ

    float3 skyColor = float3(0.45f, 0.65f, 0.95f);              // 水面に映る空の色
    float glintStrength = 1.0f;                                 // ハイライトの強さ

    float foamAmount = 0.35f;                                   // 流れに沿った白い筋の量(0 で泡なし)
    float opacity = 0.8f;                                       // 真上から見たときの不透明度
    float reflectionStrength = 0.8f;                            // 空の反射の強さ
    float useBankUV = 0.0f;                                     // 1 にすると、UV の x を川幅として岸ぎわの表現を有効にする

    float bankWidth = 0.15f;                                    // 岸ぎわの幅(川幅を 1 としたときの割合)
    float choppiness = 0.8f;                                    // 波の山のとがり具合(0 = なめらか。大きいほどとがる。上限は自動で抑えられる)
    float2 riverPad;

    // ---- 水しぶき(プレイヤーなどが水に触れたところ) ----
    float4 splashes[8];

    float splashSpeed = 90.0f;        // 波紋が広がる速さ(1秒に進むワールド距離)
    float splashRingLength = 40.0f;   // 波紋の波長
    float splashHeight = 6.0f;        // 波紋の高さ
    float splashCrown = 14.0f;        // 中心の盛り上がり(しぶき)の高さ

    float splashCrownRadius = 25.0f;  // 中心の盛り上がりの半径
    float splashLife = 2.0f;          // 水しぶきが残る時間(秒)
    float splashDecay = 1.6f;         // 波紋が弱まる速さ(大きいほど早く消える)
    float splashFoamScale = 1.0f;     // 水しぶきの泡の量
};

// 波の設定(4つの波を足す)。向きは、流れの向きからの角度差(ラジアン)。
// 長さ : waveLength に掛ける倍率 / 振幅 : 合計が約1 / 速さ : flowSpeed に掛ける倍率
static const float WAVE_ANGLE[4] = { 0.0f, 0.35f, -0.35f, 0.8f };
static const float WAVE_LEN[4] = { 1.0f, 0.55f, 0.4f, 0.22f };
static const float WAVE_AMP[4] = { 0.45f, 0.3f, 0.17f, 0.08f };
static const float WAVE_SPD[4] = { 1.0f, 0.9f, 1.1f, 0.8f };

// 流れる向き(水平面の単位ベクトル)
float2 FlowDirection()
{
    float r = radians(flowAngle);
    return float2(cos(r), sin(r));
}

// ゲルストナー波。p0 は、頂点の「元の」水平位置(メッシュの位置。動かす前)。
//   offset : 頂点を動かす量(x, z は波の進む向きへの水平移動、y は高さ)
//   normal : 動かしたあとの水面の法線
void EvalGerstner(float2 p0, out float3 offset, out float3 normal)
{
    float2 fd = FlowDirection();
    
    float2 fp = float2(-fd.y, fd.x);
    
    float sumKA = 0.0f;
    const float M_PI_2 = 6.2831853f;
    [unroll]
    for (int j = 0; j < 4;++j)
    {
        sumKA += (M_PI_2 / (waveLength * WAVE_LEN[j])) * (waveHeight * WAVE_AMP[j]);
    }

    float Q = min(choppiness, 1.0f / max(sumKA, 0.0001f));
    
    offset = float3(0.0f, 0.0f, 0.0f);
    float2 slope = float2(0.0f, 0.0f);
    float flatten = 0.0f;
    
    [unroll]
    for (int i = 0; i < 4;i++)
    {
        float2 d = fd * cos(WAVE_ANGLE[i]) + fp * sin(WAVE_ANGLE[i]);
        float k = M_PI_2 / (waveLength * WAVE_LEN[i]);
        float a = waveHeight * WAVE_AMP[i];
        
        //時間と共に波の向きに移動していく
        float phase = k * (dot(d, p0) - flowSpeed * riverTime * WAVE_SPD[i]);
        float s = sin(phase);
        float c = cos(phase);
        
        offset.xz += d * (Q * a * c); //水平方向
        offset.y += a * s; //高さ

        slope += d * (k * a * c); //法線のx,z成分
        flatten += Q * k * a * s; //法線のy成分(山では小さく,谷では大きくなる)
    }

    normal = normalize(float3(-slope.x, max(1.0f - flatten, 0.05f), -slope.y));
}

// さざ波の高さ。a = 流れに沿った座標、c = 流れに直角な座標(どちらもワールド単位)。
// 流れの向きに伸ばして(streakStretch)、下流へ動かした(riverTime * flowSpeed)ノイズを2枚重ねる
float RippleHeight(float a, float c)
{
    float t = riverTime * flowSpeed;
    float n1 = FractalNoise(float2((a - t) / streakStretch, c) * rippleScale);
    float n2 = FractalNoise(float2((a - t * 1.6f) / (streakStretch * 0.6f), c + 37.0f) * rippleScale * 1.9f);
    return n1 + n2;
}

#endif
