#include "ParticleSystem.h"
#include <algorithm>
#include <cmath>
#include "ParticleRenderer.h"
#include "../Billboard/Billboard.h"
#include "../Time/DeltaTime.h"

ParticleSystem::ParticleSystem()
{
	updater = std::make_unique<ParticleUpdater>();
	renderer = std::make_unique<ParticleRenderer>();

	// Billboard はコンストラクタで Object3DManager に登録されるので、すぐに外す
	billboard = std::make_unique<Billboard>();
	billboard->DetachFromManager();
	billboard->SetBillBoardType(false);
	billboard->SetBlendMode(blendState);
	billboard->SetBloomIntensity(1.0f);
}

ParticleSystem::~ParticleSystem()
{

}

ResultErrorHandle ParticleSystem::Load(const std::string& _path, UINT _maxParticles)
{
	loaded = false;
	particles.clear();
	maxParticles = _maxParticles > 0 ? _maxParticles : 1;
	particles.reserve(maxParticles);

	// EnableInstancing は Load の前に呼ぶ
	renderer->Init(*billboard, static_cast<UINT>(maxParticles));
	ResultErrorHandle result = billboard->Load(_path);
	loaded = billboard->IsReady();

	const Vector2 textureSize = billboard->GetTextureSize();
	sheetRect = Vector4(0.0f, 0.0f, textureSize.x, textureSize.y);

	if (!loaded && result.IsSuccess())
	{
		result.SetErrorCode(ResultErrorHandle::ErrorCode::GPUResourceCreateFailed);
	}
	return result;
}

void ParticleSystem::SetUpdater(std::unique_ptr<ParticleUpdater> _updater)
{
	if (_updater)
	{
		updater = std::move(_updater);
	}
}

void ParticleSystem::SetBlendMode(BlendState _state)
{
	blendState = _state;
	billboard->SetBlendMode(_state);
}

bool ParticleSystem::IsTransparent() const
{
	return billboard->IsTransparent();
}

void ParticleSystem::SetBloomIntensity(float _intensity)
{
	billboard->SetBloomIntensity(_intensity);
}

void ParticleSystem::SetBillBoardType(bool _yBillboard)
{
	billboard->SetBillBoardType(_yBillboard);
}

void ParticleSystem::SetRect(float _startX, float _startY, float _width, float _height)
{
	// Load の前は画像の大きさが分からないので、何もしない
	if (!loaded)
	{
		OutputDebugStringW(L"ParticleSystem::SetRect: Load の後に呼んでください\n");
		return;
	}
	// 実際の SetRect は、コマの大きさに分けて ParticleRenderer が行う
	sheetRect = Vector4(_startX, _startY, _width, _height);
}

void ParticleSystem::Update()
{
	if (!loaded)
	{
		return;
	}

	const float deltaTime = DeltaTime::GetInstance()->GetDeltaTimeMulTimeScale();

	// 先に今いる粒を進めてから、新しい粒を出す
	updater->Update(particles, deltaTime);
	emitter.Update(deltaTime, transform, particles, maxParticles, *updater);

	if (autoDestroy && particles.empty() && emitter.isFinished())
	{
		DestoryMe();
	}
}

void ParticleSystem::VertexMapping(const Camera3D* _camera)
{
	CalculateBoundingBox();
}

void ParticleSystem::CalculateBoundingBox()
{
	// 粒はワールド空間にあるので、ローカルとワールドは同じ AABB にする
	FrustumCulling::BoundingBox box;

	for (const Particle& p : particles)
	{
		// 回転や縦長の画像でもはみ出さないように、少し大きめに取る
		const float r = std::fabs(p.size) * 2.0f;

		box.min.x = (std::min)(box.min.x, p.position.x - r);
		box.min.y = (std::min)(box.min.y, p.position.y - r);
		box.min.z = (std::min)(box.min.z, p.position.z - r);

		box.max.x = (std::max)(box.max.x, p.position.x + r);
		box.max.y = (std::max)(box.max.y, p.position.y + r);
		box.max.z = (std::max)(box.max.z, p.position.z + r);
	}

	boundingBox = box;
	worldBoundingBox = box;
}

void ParticleSystem::Draw()
{
	if (!loaded)
	{
		return;
	}

	const ParticleUpdaterSettings& settings = updater->GetParticleUpdaterSettings();
	renderer->Draw(*billboard, particles, settings.sheetColumns, settings.sheetRaws, sheetRect);
}
