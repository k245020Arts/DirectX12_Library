#include "ModelCollider.h"
#include "../FBXModel/FBXModel.h"
#include "../ShaderStruct/ShaderStruct.h"

void ModelCollider::RefreshCollisionToBone()
{
	triangles.clear();
	if (model == nullptr)
		return;

	const Matrix world = model->GetWorldMatrix();
	const auto& bones = model->GetBoneMatrices();

	for (const Mesh& mesh : model->GetMeshes())
	{
		positions.clear();
		positions.reserve(mesh.Vertices.size());

		// 頂点シェーダー(BasicVS_FBX)と同じスキニングをCPUで行う
		for (const auto& vertex : mesh.Vertices)
		{
			Vector3 skinned;
			float weightSum = 0.0f;

			for (int i = 0; i < 4; ++i)
			{
				const float weight = vertex.weights[i];
				if (weight <= 0.0f || vertex.boneno[i] >= bones.size()) 
					continue;

				skinned += bones[vertex.boneno[i]].TransformPoint(vertex.position) * weight;
				weightSum += weight;
			}

			// ボーンを持たない頂点はそのまま使う
			if (weightSum < 0.001f)
				skinned = vertex.position;

			positions.push_back(world.TransformPoint(skinned));
		}

		for (size_t i = 0; i + 2 < mesh.Indices.size(); i += 3)
		{
			const Vector3& a = positions[mesh.Indices[i]];
			const Vector3& b = positions[mesh.Indices[i + 1]];
			const Vector3& c = positions[mesh.Indices[i + 2]];

			const Vector3 n = (b - a).Cross(c - a);
			if (n.Dot(n) < 1e-8f)
				continue; // 面積ゼロは除く

			triangles.push_back({ a, b, c });
		}
	}
}

void ModelCollider::InitCollisionToModel()
{
	RefreshCollisionToBone();
}

void ModelCollider::ForEachWorldTriangle(const TriangleFunc& func) const
{
	for (const CollisionTriangle& t : triangles)
	{
		func(t.a, t.b, t.c);
	}
}
