#include "PolygonCollider.h"
#include "../Primitives/Polygon3D.h"

void PolygonCollider::ForEachWorldTriangle(const TriangleFunc& func) const
{
	if (polygon == nullptr) 
		return;

	const Matrix world = polygon->GetWorldMatrix();
	const auto& vertices = polygon->GetVertices();
	const auto& indices = polygon->GetCollisionIndices();

	for (size_t i = 0; i + 2 < indices.size(); i += 3)
	{
		const Vector3 a = world.TransformPoint(vertices[indices[i]].position);
		const Vector3 b = world.TransformPoint(vertices[indices[i + 1]].position);
		const Vector3 c = world.TransformPoint(vertices[indices[i + 2]].position);

		const Vector3 n = (b - a).Cross(c - a);
		if (n.Dot(n) < 1e-8f) 
			continue; // –ÊÏƒ[ƒ‚Íœ‚­

		func(a, b, c);
	}
}
