#ifndef SHADER_HELPER
#define SHADER_HELPER

// ============================================================================
//  ShaderHelper : カスタムシェーダーを書くときの共通ヘッダー
//
//    #include "../../ShaderHelper/ShaderHelper.hlsli"      // Shader/Custom/<フォルダ>/ にあるシェーダーから
//
//  入っているもの
//    BasicShaderHeader.hlsli : VSOutput / ScenePSOutput / 変換行列(b0) など
//    MainTexture.hlsli       : MainTex(t0) / MainSampler(s0) / SampleMain(uv) / MainTexelSize()
//    UVUtil.hlsli            : ScrollUV / TileUV / RotateUV / FlipbookUV / WaveUV / PixelateUV
//    ColorUtil.hlsli         : Luminance / Grayscale / HueShift / RGBToHSV / HSVToRGB
//    Noise.hlsli             : Hash21 / ValueNoise / FractalNoise
//    SceneOutput.hlsli       : MakeSceneOutput / IsGroundShadowInstance / GroundShadowOutput(3D・FBX 用)
//
//  入っていないもの(3D形状・FBXModel だけで使う)
//    Lighting.hlsli          : SimpleLighting(ライトと影)。必要なら、別に include する
//
//  形状ごとに使えるもの
//                        t0 / s0   b1(ライト)   t1(影)   出力
//    Polygon2D 系          x         x             x       float4 : SV_TARGET
//    Texture2D / Billboard o         x             x       float4 : SV_TARGET
//    3D形状 / FBXModel     o         o             o       ScenePSOutput
//    (o = 使える  x = 使えない。使うと SetShader が false を返す)
//
//  b8 は、全ての形状で、カスタムシェーダー用の定数バッファ(名前で渡せる: Shader::SetFloat など)
// ============================================================================

#include "../2DBaseShader/BasicShaderHeader.hlsli"

#include "../Helper/MainTexture.hlsli"
#include "../Helper/UVUtil.hlsli"
#include "../Helper/ColorUtil.hlsli"
#include "../Helper/Noise.hlsli"
#include "../Helper/SceneOutput.hlsli"
#include "../Helper/DitherAlpha.hlsli"

#include "../Light/Light.hlsli"

#endif
