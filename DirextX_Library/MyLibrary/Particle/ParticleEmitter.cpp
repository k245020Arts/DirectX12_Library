#include "ParticleEmitter.h"
#include "ParticleUpdater.h"

ParticleEmitter::ParticleEmitter() : random(std::random_device{}())
{

}

ParticleEmitter::~ParticleEmitter()
{
}

void ParticleEmitter::PlayParticle()
{
	playing = true;
	cycleStart = true;
	elapsed = 0.0f;
	accumulator = 0.0f;
}

void ParticleEmitter::StopParticle()
{
	playing = false;
}

void ParticleEmitter::Brust(int _count)
{
	if (_count > 0)
	{
		pendingBurst += _count;
	}
}

bool ParticleEmitter::isFinished()
{
	// まだ一度も出していないうちは、終わった扱いにしない
	if (!hasEmitted || pendingBurst > 0)
	{
		return false;
	}
	const bool repeatingBurst = settings.loop && settings.duration > 0.0f && settings.brustCount > 0;
	return !playing || (settings.rate <= 0.0f && !repeatingBurst);
}

void ParticleEmitter::Update(float _deltaTime, const Transform& _transform, std::vector<Particle>& _particles, size_t _maxParticles, const ParticleUpdater& _updater)
{
	int count = pendingBurst;
	pendingBurst = 0;

	if (playing)
	{
		if (cycleStart) 
		{
			count += settings.brustCount > 0 ? settings.brustCount : 0;
			cycleStart = false;
		}

		if (settings.rate > 0.0f)
		{
			accumulator += settings.rate * _deltaTime;
			const int whole = static_cast<int>(accumulator);
			accumulator -= static_cast<float>(whole);
			count += whole;
		}

		elapsed += _deltaTime;

		if (settings.duration > 0.0f && elapsed >= settings.duration)
		{
			if (settings.loop)
			{
				elapsed = std::fmod(elapsed, settings.duration);
				cycleStart = true;
			}
			else
			{
				playing = false;
			}
		}
	}

	for (int i = 0; i < count && _particles.size() < _maxParticles; ++i)
	{
		Particle p = Create(_transform);
		_updater.Evaluate(p);
		_particles.push_back(p);
		hasEmitted = true;
	}
}

Particle ParticleEmitter::Create(const Transform& _transform)
{
	const Matrix matrix = Matrix::Rotation(_transform.rotation);

	Particle p;
	p.position = _transform.position + matrix.TransformDirection(settings.offset + RandomShapeOffset());
	p.velocity = matrix.TransformDirection(RandomDirection()) * settings.speed.RandomValue(random);

	const float lifetime = settings.lifeTime.RandomValue(random);
	p.lifeTime = lifetime > 0.001f ? lifetime : 0.001f;

	p.startSize = settings.size.RandomValue(random);
	p.endSize = p.startSize * settings.endSizeScale;
	p.rotation = settings.rotation.RandomValue(random);
	p.anglarVelocity = settings.anglarRoattion.RandomValue(random);
	p.startColor = settings.startColor;
	p.endColor = settings.endColor;
	return p;
}

Vector3 ParticleEmitter::RandomDirection()
{
	Vector3 axis = settings.direction.Normalize();
	if (axis.SquareSize() <= 0.0f)
	{
		axis = Vector3(0.0f, 1.0f, 0.0f);
	}

	// 円錐の中で、偏りなく向きを選ぶ
	const float cosMax = std::cos(settings.spreadAngle * DegToRad);
	ParticleEmitterSettings::Range<float> cosRange = ParticleEmitterSettings::Range(cosMax, 1.0f);
	const float z = cosRange.RandomValue(random);
	const float r = std::sqrt(z * z < 1.0f ? 1.0f - z * z : 0.0f);
	ParticleEmitterSettings::Range<float> phiRange = ParticleEmitterSettings::Range(0.0f, DirectX::XM_2PI);
	const float phi = phiRange.RandomValue(random);

	const Vector3 helper = std::fabs(axis.y) < 0.99f ? Vector3(0.0f, 1.0f, 0.0f) : Vector3(1.0f, 0.0f, 0.0f);
	const Vector3 side = helper.Cross(axis).Normalize();
	const Vector3 up = axis.Cross(side);

	return side * (r * std::cos(phi)) + up * (r * std::sin(phi)) + axis * z;
}

Vector3 ParticleEmitter::RandomShapeOffset()
{
	switch (settings.shape)
	{
	case ParticleShape::Sphere:
	{
		// 立方体の中で選んで、球の外なら選び直す
		for (;;)
		{
			ParticleEmitterSettings::Range<float> shapeRange = ParticleEmitterSettings::Range(-1.0f, 1.0f);
			const Vector3 v(shapeRange.RandomValue(random), shapeRange.RandomValue(random), shapeRange.RandomValue(random));
			if (v.SquareSize() <= 1.0f)
			{
				return v * settings.sphereRadius;
			}
		}
	}
	case ParticleShape::Box:
	{
		// 軸ごとに別の乱数を使う(Range<Vector3> だと3軸が同じ値になり、対角線上に並ぶ)
		const Vector3& half = settings.boxHalfSize;
		return Vector3(
			ParticleEmitterSettings::Range<float>(-half.x, half.x).RandomValue(random),
			ParticleEmitterSettings::Range<float>(-half.y, half.y).RandomValue(random),
			ParticleEmitterSettings::Range<float>(-half.z, half.z).RandomValue(random));
	}
	default:
		
		return Vector3();
	}
	return Vector3();
}
