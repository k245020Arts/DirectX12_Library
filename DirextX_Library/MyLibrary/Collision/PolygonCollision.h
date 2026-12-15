#pragma once
#include "../Helper/Helper.h"

class Polygon3D;

namespace PolygonCollision
{
	Vector3 ClosestPointOnTriangle(const Vector3& p, const Vector3& a, const Vector3& b, const Vector3& c);

	bool ResolveSphere(const Polygon3D* polygon, Vector3& center, float radius);

	bool Raycast(const Polygon3D* polygon, const Vector3& origin, const Vector3& direction, float maxDistance, float& outDistance);

	bool OverlapSphere(const Polygon3D* polygon, const Vector3& center, float radius);
}