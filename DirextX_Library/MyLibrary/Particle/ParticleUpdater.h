#pragma once
#include <vector>
#include "Particle.h"

struct ParticleUpdaterSettings
{
	Vector3 gravity = Vector3(0.0f, 0.0f, 0.0f); //加速度
	float drag = 0.0f; //減速度
	float fadeInRate = 0.0f; //寿命のこの割合でフェードインする

	//スプライトシート
	int sheetColumns = 0;
	int sheetRaws = 0;
	int sheetFrameCount = 0;
	float sheetFps = 0.0f;
};

class ParticleUpdater
{
public:
	ParticleUpdater();
	virtual ~ParticleUpdater();

	ParticleUpdaterSettings& GetParticleUpdaterSettings() { return settings; }
	const ParticleUpdaterSettings& GetParticleUpdaterSettings() const { return settings; }

	// 全パーティクルを進めて、寿命が来たものを取り除く
	void Update(std::vector<Particle>& _particles, float _deltaTime);

	// 経過時間から、今の大きさ・色・コマを計算する
	virtual void Evaluate(Particle& _particle) const;
private:
	ParticleUpdaterSettings settings;

	virtual void UpdateParticle(Particle& _particle,float _deltaTime);

};