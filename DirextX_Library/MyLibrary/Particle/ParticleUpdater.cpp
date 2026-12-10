#include "ParticleUpdater.h"
#include "../Easing/Easing.h"

ParticleUpdater::ParticleUpdater()
{

}

ParticleUpdater::~ParticleUpdater()
{

}

void ParticleUpdater::Update(std::vector<Particle>& _particles, float _deltaTime)
{
	for (size_t i = 0; i < _particles.size();)
	{
		Particle& p = _particles[i];
		p.age += _deltaTime;

		if (p.age >= p.lifeTime)
		{
			// ‡”Ô‚Í•`‰æ‘¤‚Å•À‚×‘Ö‚¦‚é‚Ì‚ÅA––”ö‚Æ“ü‚ê‘Ö‚¦‚ÄÁ‚·
			p = _particles.back();
			_particles.pop_back();
			continue;
		}

		UpdateParticle(p, _deltaTime);
		Evaluate(p);
		++i;
	}
}

void ParticleUpdater::UpdateParticle(Particle& _particle, float _deltaTime)
{
	_particle.velocity += settings.gravity * _deltaTime;

	if (settings.drag > 0.0f)
	{
		const float keep = 1.0f - settings.drag * _deltaTime;
		_particle.velocity *= keep > 0.0f ? keep : 0.0f;
	}

	_particle.position += _particle.velocity * _deltaTime;
	_particle.rotation += _particle.anglarVelocity * _deltaTime;
}

void ParticleUpdater::Evaluate(Particle& _particle) const
{
	const float t = _particle.LifeRate();

	_particle.size = Easing::Lerp<float>(_particle.startSize, _particle.endSize, t);

	_particle.color.x = Easing::Lerp<float>(_particle.startColor.x, _particle.endColor.x, t);
	_particle.color.y = Easing::Lerp<float>(_particle.startColor.y, _particle.endColor.y, t);
	_particle.color.z = Easing::Lerp<float>(_particle.startColor.z, _particle.endColor.z, t);
	_particle.color.w = Easing::Lerp<float>(_particle.startColor.w, _particle.endColor.w, t);

	if (settings.fadeInRate > 0.0f && t < settings.fadeInRate)
	{
		_particle.color.w *= t / settings.fadeInRate;
	}

	const int columns = settings.sheetColumns > 1 ? settings.sheetColumns : 1;
	const int rows = settings.sheetRaws > 1 ? settings.sheetRaws : 1;
	const int total = columns * rows;
	int count = settings.sheetFrameCount;
	if (count <= 0 || count > total)
	{
		count = total;
	}

	int frame = 0;
	if (settings.sheetFps > 0.0f)
	{
		frame = static_cast<int>(_particle.age * settings.sheetFps) % count;
	}
	else
	{
		frame = static_cast<int>(t * count);
		if (frame >= count)
		{
			frame = count - 1;
		}
	}
	_particle.frame = static_cast<uint32_t>(frame);
}

