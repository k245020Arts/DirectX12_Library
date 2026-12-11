#include "ParticleRenderer.h"
#include "../Billboard/Billboard.h"
#include "../Instancing/InstanceBatch.h"

ParticleRenderer::ParticleRenderer()
{
}

ParticleRenderer::~ParticleRenderer()
{
}

void ParticleRenderer::Init(Billboard& _billboard, UINT _capacity)
{
	batch = std::make_shared<InstanceBatch>(_capacity);
	appliedRect = Vector4(); // Load で全体表示に戻るので、次の描画で設定し直す
	_billboard.EnableInstancing(batch);
}

void ParticleRenderer::Draw(Billboard& _billboard, const std::vector<Particle>& _particles,int _sheetColumns, int _sheetRows, const Vector4& _sheetRect)
{
	if (!batch || _particles.empty() || !_billboard.IsReady())
	{
		return;
	}

	// 四角形と UV を、1コマの大きさにする(頂点の書き換えは、変わったときだけ)
	const int columns = _sheetColumns > 1 ? _sheetColumns : 1;
	const int rows = _sheetRows > 1 ? _sheetRows : 1;
	const Vector4 frameRect(_sheetRect.x, _sheetRect.y, _sheetRect.z / columns, _sheetRect.w / rows);
	if (frameRect.x != appliedRect.x || frameRect.y != appliedRect.y || frameRect.z != appliedRect.z || frameRect.w != appliedRect.w)
	{
		_billboard.SetRect(frameRect);
		appliedRect = frameRect;
	}

	const float quadWidth = _billboard.GetQuadSize().x;
	if (quadWidth <= 0.0f)
	{
		return;
	}
	const Vector4 uv = _billboard.GetUVRect();

	batch->Clear();
	for (const Particle& p : _particles)
	{
		// size は横幅(ワールド単位)。縦横比は四角形(コマ)のまま
		const float scale = p.size / quadWidth;
		const Matrix world = Matrix::Scale(Vector3(scale, scale, scale)) * Matrix::Translation(p.position);

		const int column = static_cast<int>(p.frame) % columns;
		const int row = (static_cast<int>(p.frame) / columns) % rows;

		// userData : x = 回転 / yz = UV のずらし量(2DTextureVertexShader.hlsl と合わせる)
		batch->Add(world, Vector3(p.rotation, column * uv.z, row * uv.w), p.color);
	}

	_billboard.DrawInstances();
}
