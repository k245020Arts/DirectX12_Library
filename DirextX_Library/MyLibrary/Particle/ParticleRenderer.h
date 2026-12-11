#pragma once
#include <memory>
#include <vector>
#include "Particle.h"
#include "../ShaderStruct/ShaderStruct.h"

class Billboard;
class InstanceBatch;

// パーティクルを、Billboard のインスタンシング描画でまとめて描くクラス。
// シェーダー・パイプライン・テクスチャは Billboard、GPU への転送とカリングは InstanceBatch が担当するので、
// ここでは 1粒ごとのワールド行列・色・UV を InstanceBatch に詰めるだけ
class ParticleRenderer
{
public:
	ParticleRenderer();
	~ParticleRenderer();

	// Billboard::Load の前に呼ぶ(最大数ぶんの InstanceBatch を作って、Billboard に渡す)
	void Init(Billboard& _billboard, UINT _capacity);

	// _sheetRect : スプライトシート全体の範囲(ピクセル。開始X, 開始Y, 幅, 高さ)
	void Draw(Billboard& _billboard, const std::vector<Particle>& _particles,int _sheetColumns, int _sheetRows, const Vector4& _sheetRect);

private:
	ParticleRenderer(const ParticleRenderer&) = delete;
	ParticleRenderer& operator=(const ParticleRenderer&) = delete;

	std::shared_ptr<InstanceBatch> batch;
	Vector4 appliedRect = Vector4(); // 今 Billboard に設定している、1コマぶんの範囲
};
