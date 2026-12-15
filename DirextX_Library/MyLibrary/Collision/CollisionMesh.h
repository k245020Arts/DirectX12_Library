#pragma once
#include <functional>
#include "../Helper/Vector/VectorHelper.h"

// 当たり判定に使える三角形の集まり
class CollisionMesh
{
public:
	using TriangleFunc = std::function<void(const Vector3&, const Vector3&, const Vector3&)>;

	virtual ~CollisionMesh() = default;

	// ワールド座標の三角形を1枚ずつ func に渡す
	virtual void ForEachWorldTriangle(const TriangleFunc& func) const = 0;
};
