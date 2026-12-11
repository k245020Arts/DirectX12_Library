#pragma once
#include "../SingleTon/SingletonBase.h"
#include <memory>

class PostEffectPipeline;
class GaussianBlur;
class BloomEffect;
class DistortionPostEffect;
class FogEffect;
class ShadowMap;
class ShadowCamera;
class ShadowMapDebug;
class RenderPass;
class MotionBlur;
class Vignette;
class ScreenCracks;

class PostEffectCreater : public SingletonBase<PostEffectCreater>
{
public:
	PostEffectCreater();
	~PostEffectCreater();

	void Init();
	void Update();

	void EnableGaussainBlur(bool _enable);
	void EnableDistortion(bool _enable);
	void EnableBloom(bool _enable);
	void SetFogEffect(bool _enable);
	void SetMotionBlur(bool _enable);
	void SetVignette(bool _enable);

	// -----------------------------------------------------------------
	// 他の cpp からポストエフェクトを操作するためのアクセサ
	// 例: GetBloom()->SetIntensity(1.5f);
	//     GetBloom()->SetEnabled(true);
	// 戻り値は nullptr の可能性があるため、使用前にチェックすること。
	// -----------------------------------------------------------------
	BloomEffect* GetBloom() const { return bloom; }
	GaussianBlur* GetGaussianBlur() const { return gaussianBlur; }
	DistortionPostEffect* GetDistortion() const { return distortion; }
	FogEffect* GetFog() const { return fog; }
	MotionBlur* GetMotionBlur() const { return motionBlur; }
	Vignette* GetVignette() const { return vignette; }
	ScreenCracks* GetScreenCracks() const { return screenCracks; }
	PostEffectPipeline* GetPipeline() const { return postEffectPipeline.get(); }

private:

	// ポストエフェクト(RenderTarget / RenderPass も内部で自動管理)
	std::unique_ptr<PostEffectPipeline> postEffectPipeline;

	// 個別に操作したいエフェクト(所有権は postEffectPipeline が持つので delete しない)
	BloomEffect* bloom = nullptr;
	GaussianBlur* gaussianBlur = nullptr;
	DistortionPostEffect* distortion = nullptr;
	FogEffect* fog = nullptr;
	MotionBlur* motionBlur =nullptr;
	Vignette* vignette =nullptr;
	ScreenCracks* screenCracks =nullptr;

	friend class SingletonBase<PostEffectCreater>;

};