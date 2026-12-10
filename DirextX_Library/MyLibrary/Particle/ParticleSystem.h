#pragma once
#include <vector>
#include <memory>
#include "../Object3D/Object3D.h"
#include "../ShaderStruct/ShaderStruct.h"
#include "Particle.h"
#include "ParticleEmitter.h"
#include "ParticleUpdater.h"

class Billboard;
class ParticleRenderer;

class ParticleSystem : public Object3D
{
public:
	ParticleSystem();
	~ParticleSystem() override;

	// 画像を読み込んで使えるようにする。_maxParticles は同時に存在できる最大数。
	// 画像が見つからないときは、代わりの色で描画しつつ失敗を返す
	ResultErrorHandle Load(const std::string& _path, UINT _maxParticles = 1000);

	ParticleEmitter& GetEmitter() { return emitter; }
	ParticleUpdater& GetUpdater() { return *updater; }

	// 独自の動きをする Updater に差し替える(設定は差し替え先のものになる)
	void SetUpdater(std::unique_ptr<ParticleUpdater> _updater);

	void Play() { emitter.PlayParticle(); }
	void Stop() { emitter.StopParticle(); }
	void Burst(int _count) { emitter.Brust(_count); }
	void Clear() { particles.clear(); }

	size_t GetParticleCount() const { return particles.size(); }

	// true にすると、出し終わって粒が全部消えたときに自分を削除する。
	// 削除された後は、持っているポインタを使わないこと
	void SetAutoDestroy(bool _enable) { autoDestroy = _enable; }

	void SetBlendMode(BlendState _state) { blendState = _state; }
	void SetBloomIntensity(float _intensity);

	// ---- Billboard の設定 ----
	void SetBillBoardType(bool _yBillboard);                                // true : Y軸のみ / false : 全方向(初期値)
	void SetRect(float _startX, float _startY, float _width, float _height); // 画像の切り抜き(Load の後に呼ぶ)

	bool IsTransparent() const override { return blendState != BlendState::NO_BLEND; }
	void CalculateBoundingBox() override;

private:
	void Update() override;
	void VertexMapping(const Camera3D* _camera) override;
	void Draw() override;

	std::unique_ptr<Billboard> billboard;
	ParticleEmitter emitter;
	std::unique_ptr<ParticleUpdater> updater;
	std::unique_ptr<ParticleRenderer> renderer;
	std::vector<Particle> particles;

	size_t maxParticles = 0;
	BlendState blendState = BlendState::ALPHA;
	bool autoDestroy = false;
	bool loaded = false;


};
