#pragma once
#include "../Object2D/Object2D.h"

class VertexBuffer;
class ConstBuffer;
class PipelineState;
class RootSignature;
class IndexBuffer;

class Polygon2D : public Object2D
{
public:
	/// <summary>
	/// 塗りつぶすかを決める
	/// </summary>
	/// <param name="_fill">塗りつぶす場合はtrue</param>
	virtual void SetFill(bool _fill);

	virtual void SetColor(const Rgb& _rgb);
	virtual void SetColor(const Vector3& _rgb);

	void SetBlendMode(BlendState _blendState);

	void SetAlpha(float _alphaValue);

protected:

	void Init(const std::vector<Vertex>& _vertices,const std::vector<uint32_t>& _indices);

	void SetPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology,std::wstring _VSfilePath, std::string _VSentryPoint, std::wstring _PSfilePath, std::string _PSentryPoint);
	void SetWireFramePipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology,std::wstring _VSfilePath, std::string _VSentryPoint, std::wstring _PSfilePath, std::string _PSentryPoint);

    void Set2DMatrix();

	// ShaderSupport : カスタムシェーダー用のパイプライン情報
	ShaderPipelineParams GetShaderPipelineParams() const override;

	D3D12_PRIMITIVE_TOPOLOGY_TYPE pipelineTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; // SetPipelineState で渡されたもの

	std::unique_ptr<VertexBuffer> vertexBuffer;
	std::unique_ptr<RootSignature> rootSignature;
	std::unique_ptr<PipelineState> pipelineState;
	std::unique_ptr<PipelineState> wireFramePipelineState;
	std::unique_ptr<IndexBuffer> indexBuffer;

	std::vector<std::shared_ptr<ConstBuffer>> constBuffer;

	bool useIndex;

	UINT indexSize;
	UINT polygonSize;

	std::vector<Vertex>vertices;

	D3D12_PRIMITIVE_TOPOLOGY drawType;

	virtual void Draw() override;

	bool fillMode;

	Vector4 uvRect;
};