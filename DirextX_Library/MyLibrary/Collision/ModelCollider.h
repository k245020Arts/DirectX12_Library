#pragma once
#include <vector>
#include "CollisionMesh.h"

class FBXModel;

// FBXModel の当たり判定。ボーン変形にも対応する
class ModelCollider : public CollisionMesh
{
public:
	explicit ModelCollider(const FBXModel* _model) : model(_model) {}

	// 今の姿勢と位置で三角形を作り直す
	// 動くモデルは毎フレーム、動かないモデルは配置後に1回呼ぶ
	void Update();

	void ForEachWorldTriangle(const TriangleFunc& func) const override;

private:
	struct CollisionTriangle { Vector3 a, b, c; };

	const FBXModel* model;                     // 持ち主ではないので delete しない
	std::vector<CollisionTriangle> triangles;
	std::vector<Vector3> positions;            // 変形後の頂点（作業用）
};
