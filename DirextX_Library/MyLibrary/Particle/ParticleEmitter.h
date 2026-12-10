#pragma once
#include <random>
#include <vector>
#include "Particle.h"
#include "../ShaderStruct/ShaderStruct.h"

class ParticleUpdater;

enum class ParticleShape
{
	None = -1,
	Point, //一点
	Sphere, //球の中
	Box, //箱の中
};

struct ParticleEmitterSettings
{
	template <typename T>
	struct Range
	{
		T minimum;
		T maximum;

		Range() : minimum(T()), maximum(T()) {}

		Range(T _min, T _max) : minimum(_min), maximum(_max) {}

		T RandomValue(std::mt19937& random) const
		{
			const float t = std::uniform_real_distribution<float>(0.0f, 1.0f)(random);

			return minimum + (maximum - minimum) * t;
		}
	};

	//発生方法
	float rate = 30.0f;// 1秒あたりの発生数
	int brustCount = 1;
	float duration = 0.0f;
	bool loop = true;

	//発生する場所
	ParticleShape shape = ParticleShape::Point;
	Vector3 offset = Vector3();
	float sphereRadius = 30.0f;
	Vector3 boxHalfSize = Vector3(50.0f, 0.0f, 50.0f);

	// 飛ぶ向きと速さ
	Vector3 direction = Vector3(0.0f, 1.0f, 0.0f);
	float spreadAngle = 20.0f; //Directionからの広がり
	Range<float> speed = Range(50.0f,100.0f);

	// 1粒の見た目と寿命(maxとminの間でランダムに動く)
	Range<float> lifeTime = Range(1.0f, 2.0f);
	Range<float> size = Range(20.0f, 30.0f);
	float endSizeScale = 1.0f; //消えるときのサイズ
	Range<float> rotation = Range(0.0f, 0.0f);
	Range<float> anglarRoattion = Range(0.0f, 0.0f);
	Vector4 startColor = Vector4(1.0f, 1.0f, 1.0f, 1.0f);
	Vector4 endColor = Vector4(1.0f, 1.0f, 1.0f, 1.0f);
};

class ParticleEmitter
{
public:
	ParticleEmitter();
	~ParticleEmitter();

	ParticleEmitterSettings& GetParticleEmitterSettings() { return settings; }
	const ParticleEmitterSettings& GetParticleEmitterSettings()const { return settings; }

	void PlayParticle();
	void StopParticle();
	void Brust(int _count);

	bool isPlayingParticle() { return playing; }
	bool isFinished();
	
	void Update(float _deltaTime, const Transform& _transform, std::vector<Particle>& _particles, size_t _maxParticles, const ParticleUpdater& _updater);

private:

	Particle Create(const Transform& _transform);
	Vector3 RandomDirection();
	Vector3 RandomShapeOffset();

	ParticleEmitterSettings settings;
	std::mt19937 random;

	bool playing = true;
	bool cycleStart = true;  // 次の Update で burstCount を出す
	bool hasEmitted = false;
	float elapsed = 0.0f;
	float accumulator = 0.0f; // 端数の持ち越し
	int pendingBurst = 0;
};