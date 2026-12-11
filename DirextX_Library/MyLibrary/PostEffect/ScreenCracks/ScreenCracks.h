#pragma once
#include "../PostEffect.h"
#include "../PostEffectParam.h"

class RenderTarget;

struct CrackParam
{
    float progress;   // 割れ具合・進行度 (0.0 ～ 1.0)
    float scale;      // 破片の細かさ (例: 8.0 ～ 15.0)
    float refraction; // 屈折・ズレの強さ (例: 0.05)
    float crackWidth; // ひび割れ線の太さ (例: 0.03)
    float breakProgress; // 崩落の進行度 (0.0 ～ 1.0)
    float padding[3];    // 定数バッファは16byte単位
};


class ScreenCracks : public PostEffect
{
public:
    ScreenCracks();
    ~ScreenCracks();

    bool Init() override;

    void Draw() override;

    std::vector<PostEffectPassInfo> CreatePasses() override;

    void Reset();

    /*void SetStrength(float _strngth) { param.Edit().gBlurStrength = _strngth; }
    float GetStrength() { return param.Get().gBlurStrength; };

    void SetSampleCount(int _sampleCount) { param.Edit().gSampleCount = _sampleCount; }
    int GetSampleCount() { return param.Get().gSampleCount; };*/

    //bool NeedsSceneDepth() const override { return true; }
private:

    PostEffectParam<CrackParam> param;

    void DrawScreenCracks();

    float holdTimer = 0.0f; // ひびが入りきってから崩れるまでの待ち時間
};
