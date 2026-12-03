#ifndef SHADER_HELPER_UV_UTIL
#define SHADER_HELPER_UV_UTIL

// ============================================================================
//  UV の加工
//  ※ SetRect(uvRect) で画像の一部を切り出している形状では、UV が画像全体の中の位置になっている。
//     スクロールなどを掛けると、切り出し範囲の外の絵も見える
// ============================================================================

// スクロール。speed が正のとき、絵が +U(右)・+V(下) へ流れて見える。time は経過時間(秒)
float2 ScrollUV(float2 uv, float2 speed, float time)
{
    return uv - speed * time;
}

// 繰り返し。tiling が 2 なら、画像が縦横2回ずつ並ぶ
float2 TileUV(float2 uv, float2 tiling)
{
    return uv * tiling;
}

// center を中心に、angle(ラジアン)だけ回す
float2 RotateUV(float2 uv, float angle, float2 center)
{
    float s, c;
    sincos(angle, s, c);
    float2 p = uv - center;
    return float2(p.x * c - p.y * s, p.x * s + p.y * c) + center;
}

// フリップブック。画像が columns x rows の格子で並んでいるとき、frame 番目のコマを読む。
// uv は 0~1 のコマの中の位置
float2 FlipbookUV(float2 uv, uint columns, uint rows, uint frame)
{
    frame = frame % (columns * rows);
    uint col = frame % columns;
    uint row = frame / columns;
    float2 cell = float2(1.0f / columns, 1.0f / rows);
    return (float2(col, row) + uv) * cell;
}

// 波うつように歪ませる。amplitude: 歪みの大きさ(UV)、frequency: 波の細かさ、speed: 動く速さ
float2 WaveUV(float2 uv, float amplitude, float frequency, float speed, float time)
{
    float phase = time * speed;
    return uv + float2(sin(uv.y * frequency + phase), cos(uv.x * frequency + phase)) * amplitude;
}

// モザイク。cells は縦横の分割数
float2 PixelateUV(float2 uv, float2 cells)
{
    return (floor(uv * cells) + 0.5f) / cells;
}

#endif
