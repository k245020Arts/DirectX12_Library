#pragma once
#include "CollisionMesh.h"

class Polygon3D;

// Polygon3D（Box3D など）の当たり判定
class PolygonCollider : public CollisionMesh
{
public:
	explicit PolygonCollider(const Polygon3D* _polygon) : polygon(_polygon) {}

	// 呼ばれた時点の位置と形で計算する
	void ForEachWorldTriangle(const TriangleFunc& func) const override;

private:
	const Polygon3D* polygon; // 持ち主ではないので delete しない
};
