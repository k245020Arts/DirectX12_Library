#pragma once
#include <memory>
#include <vector>
#include <cstdint>
#include <d3d12.h>
#include "Particle.h"
#include "../Comptr.h"
#include "../ShaderStruct/ShaderStruct.h"

class Billboard;
class ConstBuffer;

// パーティクルをまとめて描くクラス。
// 四角形の頂点・インデックス・テクスチャ・ルートシグネチャは Billboard のものを借りて、
// 1粒ごとのデータだけを自分で持ち、1回の DrawIndexedInstanced で描く
class ParticleRenderer
{
public:
	ParticleRenderer();
	~ParticleRenderer();

	// _billboard は Load 済みであること
	bool Init(const Billboard& _billboard, UINT _capacity);

	void Draw(const Billboard& _billboard, const std::vector<Particle>& _particles, BlendState _blend, int _sheetColumns, int _sheetRows);

	// 0 なら Bloom ターゲットを光らせない
	void SetBloomIntensity(float _intensity) { bloomIntensity = _intensity; }

private:
	ParticleRenderer(const ParticleRenderer&) = delete;
	ParticleRenderer& operator=(const ParticleRenderer&) = delete;

	struct InstanceData
	{
		Vector4 positionRotation = Vector4();
		Vector2 size = Vector2();
		Vector4 color = Vector4();
		Vector4 uvRect = Vector4();
	};

	struct CameraParam
	{
		Vector4 position;
		Vector4 up;
		float bloomIntensity;
		float yAxisOnly;
		Vector2 pad;
	};

	static constexpr int BlendCount = 5;

	bool CreatePipeline(ID3D12RootSignature* _rootSignature, BlendState _blend);

	UINT capacity = 0;
	float bloomIntensity = 1.0f;
	bool inited = false;

	ComPtr<ID3D12PipelineState> pipelines[BlendCount];

	ComPtr<ID3D12Resource> instanceBuffer[FRAME_BUFFER_COUNT];
	InstanceData* mapped[FRAME_BUFFER_COUNT] = {};
	D3D12_VERTEX_BUFFER_VIEW instanceView[FRAME_BUFFER_COUNT] = {};

	std::unique_ptr<ConstBuffer> matrixBuffer[FRAME_BUFFER_COUNT];
	std::unique_ptr<ConstBuffer> cameraBuffer[FRAME_BUFFER_COUNT];

	std::vector<std::pair<float, size_t>> order; // 並べ替え用(奥行き, 番号)

};