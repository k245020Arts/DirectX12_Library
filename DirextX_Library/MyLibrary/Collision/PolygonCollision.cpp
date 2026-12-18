#include "PolygonCollision.h"
#include "CollisionMesh.h"
#include <DirectXCollision.h>

Vector3 PolygonCollision::ClosestPointOnTriangle(const Vector3& p, const Vector3& a, const Vector3& b, const Vector3& c)
{
	const Vector3 ab = b - a;
	const Vector3 ac = c - a;
	const Vector3 ap = p - a;
	const float d1 = ab.Dot(ap);
	const float d2 = ac.Dot(ap);
	if (d1 <= 0.0f && d2 <= 0.0f) 
		return a;                      // 頂点a

	const Vector3 bp = p - b;
	const float d3 = ab.Dot(bp);
	const float	d4 = ac.Dot(bp);
	if (d3 >= 0.0f && d4 <= d3) 
		return b;                        // 頂点b

	const float vc = d1 * d4 - d3 * d2;
	if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f)                  // 辺ab
		return a + ab * (d1 / (d1 - d3));

	const Vector3 cp = p - c;
	const float d5 = ab.Dot(cp); 
	const float d6 = ac.Dot(cp);
	if (d6 >= 0.0f && d5 <= d6) 
		return c;                        // 頂点c

	const float vb = d5 * d2 - d1 * d6;
	if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)                  // 辺ac
		return a + ac * (d2 / (d2 - d6));

	const float va = d3 * d6 - d5 * d4;
	if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f)    // 辺bc
		return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));

	const float denom = 1.0f / (va + vb + vc);                   // 面の内側
	return a + ab * (vb * denom) + ac * (vc * denom);
}

bool PolygonCollision::ResolveSphere(const CollisionMesh* mesh, Vector3& center, float radius)
{
	if (mesh == nullptr)
	{
		return false;
	}
		
	bool hit = false;
	

	mesh->ForEachWorldTriangle([&](const Vector3& a, const Vector3& b, const Vector3& c)
	{
		const Vector3 diff = center - ClosestPointOnTriangle(center, a, b, c);
		const float distSq = diff.Dot(diff);
		if (distSq >= radius * radius) 
			return; // 次の三角形へ

		hit = true;
		const float dist = std::sqrt(distSq);

		if (dist > 1e-6f)
		{
			center = center + diff * ((radius - dist) / dist);
		}
		else
		{
			// 中心が面の上にある場合は、面の法線方向へ押し出す
			Vector3 n = (b - a).Cross(c - a);
			center = center + n * (radius / std::sqrt(n.Dot(n)));
		}
	});

	return hit;
}

bool PolygonCollision::Raycast(const CollisionMesh* mesh, const Vector3& origin, const Vector3& direction, float maxDistance, float& outDistance)
{
	if (mesh == nullptr) 
		return false;

	const DirectX::XMVECTOR o = DirectX::XMLoadFloat3(&origin);
	const DirectX::XMVECTOR d = DirectX::XMLoadFloat3(&direction);

	bool hit = false;
	float nearest = maxDistance;

	mesh->ForEachWorldTriangle([&](const Vector3& a, const Vector3& b, const Vector3& c)
	{
		float dist = 0.0f;
		if (DirectX::TriangleTests::Intersects(o, d,
			DirectX::XMLoadFloat3(&a), DirectX::XMLoadFloat3(&b), DirectX::XMLoadFloat3(&c), dist)
			&& dist <= nearest)
		{
			nearest = dist;
			hit = true;
		}
	});

	if (hit) 
		outDistance = nearest;
	return hit;
}

bool PolygonCollision::OverlapSphere(const CollisionMesh* mesh, const Vector3& center, float radius)
{
	if (mesh == nullptr)
		return false;

	bool hit = false;

	mesh->ForEachWorldTriangle([&](const Vector3& a, const Vector3& b, const Vector3& c)
	{
		if (hit)
		   return; // 1枚当たれば残りは調べない

		const Vector3 diff = center - ClosestPointOnTriangle(center, a, b, c);
		hit = diff.Dot(diff) < radius * radius;
	});

	return hit;
}
