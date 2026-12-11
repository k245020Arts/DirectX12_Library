Texture2D SceneTex : register(t0); // 元のゲーム画面テクスチャ
SamplerState SampLinear : register(s0);

cbuffer BreakParams : register(b0)
{
    float progress; // 割れ具合・進行度 (0.0 ～ 1.0)
    float scale; // 破片の細かさ (例: 8.0 ～ 15.0)
    float refraction; // 屈折・ズレの強さ (例: 0.05)
    float crackWidth; // ひび割れ線の太さ (例: 0.03)
    float breakProgress; // 崩落の進行度 (0.0 ～ 1.0)
};

struct PSInput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD;
};


// 2Dランダム関数
float2 Hash22(float2 p)
{
    p = float2(dot(p, float2(127.1, 311.7)), dot(p, float2(269.5, 183.3)));
    return frac(sin(p) * 43758.5453);
}

// 点 q がどの破片に属するかを調べる。edge は破片の境界までの近さ
void FindShard(float2 q, out float2 closestCell, out float edge)
{
    float2 i_st = floor(q);
    float2 f_st = frac(q);

    float minDist = 8.0;
    float secondMinDist = 8.0;
    closestCell = float2(0, 0);

    // 周辺3x3セルを探索して一番近い母点（破片の中心）を探す
    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            float2 neighbor = float2(x, y);
            float2 pointOffset = Hash22(i_st + neighbor);
            float2 diff = neighbor + pointOffset - f_st;
            float dist = length(diff);

            if (dist < minDist)
            {
                secondMinDist = minDist;
                minDist = dist;
                closestCell = i_st + neighbor;
            }
            else if (dist < secondMinDist)
            {
                secondMinDist = dist;
            }
        }
    }

    edge = secondMinDist - minDist;
}

// 破片 q の位置の色（屈折＋ひびの線）
float4 ShadeShard(float2 q, float2 cell, float edge, float2 toUV)
{
    // 破片ごとの固有ランダム値（ズレ方向）
    float2 cellRand = (Hash22(cell) - 0.5) * 2.0;

    // 1. UVをずらして屈折・飛散を表現
    float2 displacedUV = q * toUV + cellRand * refraction * progress;
    float4 color = SceneTex.SampleLevel(SampLinear, clamp(displacedUV, 0.001, 0.999), 0);

    // 2. 破片の境界線（ひび割れ）の描画
    // 1番近い点と2番目に近い点の距離の差が小さい＝境界線
    float crack = smoothstep(crackWidth * progress, 0.0, edge);

    // ひび割れ部分を白く光らせる（加算）
    color.rgb += crack * 0.6 * progress;

    return color;
}

float4 PSMain(PSInput input) : SV_TARGET
{
    // 進行度が0ならそのまま出力
    if (progress <= 0.001)
        return SceneTex.Sample(SampLinear, input.uv);

    // アスペクト比補正（16:9前提の例）
    float2 aspect = float2(1.777, 1.0);
    float2 st = input.uv * aspect * scale;
    float2 toUV = 1.0 / (aspect * scale);

    float2 cell;
    float edge;

    // 崩れる前（ひびが入るだけ）
    if (breakProgress <= 0.0)
    {
        FindShard(st, cell, edge);
        return ShadeShard(st, cell, edge, toUV);
    }

    // 崩落中：このピクセルに落ちてきている破片を探す
    // 破片は下にしか動かないので、同じ高さより上にある破片だけを調べればよい
    int column = (int) floor(st.x);
    int lastRow = min((int) floor(st.y + 1.5), (int) ceil(scale));

    [loop]
    for (int row = lastRow; row >= -1; row--)
    {
        [loop]
        for (int col = column - 3; col <= column + 3; col++)
        {
            float2 id = float2(col, row);
            float2 center = id + Hash22(id);
            float2 rnd = Hash22(id + 17.3);

            // 下の破片ほど先に落ちる（少しばらつきを付ける）
            float delay = (1.0 - saturate(center.y / scale)) * 0.25 + rnd.x * 0.15;
            float t = saturate((breakProgress - delay) / 0.6);

            // t*t で重力のように加速。画面の外まで落とす
            float2 move = float2((rnd.x - 0.5) * 1.6 * t, t * t * (scale + 3.0));
            float2 local = st - center - move;

            // 遠すぎる破片は飛ばす（軽量化）
            if (dot(local, local) > 2.25)
                continue;

            // 逆回転して、落ちる前の位置を求める
            float s, c;
            sincos(-(rnd.y - 0.5) * 3.0 * t, s, c);
            float2 q = center + float2(local.x * c - local.y * s, local.x * s + local.y * c);

            float2 owner;
            FindShard(q, owner, edge);

            // その位置がこの破片の内側なら描画する
            if (all(abs(owner - id) < 0.5))
            {
                float4 color = ShadeShard(q, id, edge, toUV);
                // 奥の画面と見分けられるように、落ちる破片を少しだけ明るくする
                color.rgb += 0.08 * saturate(breakProgress * 8.0);
                return color;
            }
        }
    }

    // 破片が無いところは、奥にある次の画面
    // 今回はシーンを切り替えないので、元の描画をそのまま出す
    return SceneTex.SampleLevel(SampLinear, input.uv, 0);
}
