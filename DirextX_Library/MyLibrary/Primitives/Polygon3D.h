#pragma once
#include "../Object3D/Object3D.h"
#include <memory>
#include "../Texture/TextureLoader.h"
#include "../DescriptorHeap/DescriptorHeap.h"
#include "../light/Light.h"

class VertexBuffer;
class ConstBuffer;
class PipelineState;
class RootSignature;
class IndexBuffer;

class Polygon3D : public Object3D
{
public:
	Polygon3D();
	~Polygon3D();

	/// <summary>
	/// 塗りつぶすかを決める
	/// </summary>
	/// <param name="_fill">塗りつぶす場合はtrue</param>
	virtual void SetFill(bool _fill);

	virtual void SetColor(const Vector3& _color);
	virtual void SetColor(const Rgb& _rgb);

	void SetBlendMode(BlendState _blendState);

	void SetAlpha(float _alphaValue);
	void SetGroundShadow(bool _groundShadow) { groundShadow = _groundShadow; }

	void CalculateBoundingBox() override;

	bool IsTransparent() const override { return blendState != BlendState::NO_BLEND; }

	// ワールド座標の三角形を1枚ずつ f(a, b, c) に渡す
	template<class F>
	void ForEachWorldTriangle(F&& f) const
	{
		const Matrix world = Matrix::Scale(transform.scale) * Matrix::Rotation(transform.rotation) * Matrix::Translation(transform.position);

		for (size_t i = 0; i + 2 < collisionIndices.size(); i += 3)
		{
			const Vector3 a = world.TransformPoint(vertices[collisionIndices[i]].position);
			const Vector3 b = world.TransformPoint(vertices[collisionIndices[i + 1]].position);
			const Vector3 c = world.TransformPoint(vertices[collisionIndices[i + 2]].position);

			// 面積ゼロの三角形は飛ばす
			const Vector3 n = (b - a).Cross(c - a);
			if (n.Dot(n) < 1e-8f) 
				continue;

			f(a, b, c);
		}
	}

protected:

	void Update()override;
	void Draw()override;

	void DrawShadow(const ShadowCamera& _camera, const ShadowMap& _shadowMap) override;

	void CreateWhiteTextureHandle();
	void SetShadowPipelineState();

	// ShaderSupport : カスタムシェーダー用のパイプライン情報
	ShaderPipelineParams GetShaderPipelineParams() const override;

	D3D12_PRIMITIVE_TOPOLOGY_TYPE pipelineTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; // SetPipelineState で渡されたもの

	void VertexMapping(const Camera3D* _camera)override;
	void Init(const std::vector<Vertex>& _vertices, const std::vector<uint32_t>& _indices);

	void SetPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology, std::wstring _VSfilePath, std::string _VSentryPoint, std::wstring _PSfilePath, std::string _PSentryPoint);
	void SetWireFramePipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology, std::wstring _VSfilePath, std::string _VSentryPoint, std::wstring _PSfilePath, std::string _PSentryPoint);

	std::unique_ptr<VertexBuffer> vertexBuffer = nullptr;
	std::unique_ptr<RootSignature> rootSignature = nullptr;
	std::unique_ptr<RootSignature> shadowRootSignature = nullptr;
	std::unique_ptr<PipelineState> pipelineState = nullptr;
	std::unique_ptr<PipelineState> wireFramePipelineState = nullptr;
	std::unique_ptr<IndexBuffer> indexBuffer = nullptr;

	std::vector<std::shared_ptr<ConstBuffer>> constBuffer;
	std::vector<std::shared_ptr<ConstBuffer>> shadowConstBuffer;
	std::vector<std::shared_ptr<ConstBuffer>> lightConstBuffer;

	bool useIndex = true;

	UINT indexSize = 0;
	UINT polygonSize = 0;

	std::vector<Vertex>vertices;
	std::vector<uint32_t> collisionIndices; // 判定用（常に塗りつぶし用の並び）

	D3D12_PRIMITIVE_TOPOLOGY drawType;

	bool fillMode = true;

	Vector4 uvRect = Vector4();

	TextureData textureData = TextureData();

	// SRV
	DescriptorHandle* descriptorHandle = nullptr;

	Vector3 baseColor = Vector3();

	bool groundShadow = false;
	DescriptorHandle* shadowMapHandle = nullptr;
	std::unique_ptr<PipelineState> shadowPipelineState;

	BlendState blendState = BlendState::NO_BLEND;

	
};