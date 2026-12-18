#pragma once
#include <vector>
#include "CollisionMesh.h"

class FBXModel;

// FBXModel の当たり判定。ボーン変形にも対応する
class ModelCollider : public CollisionMesh
{
public:
	explicit ModelCollider(const FBXModel* _model) : model(_model) {}

	
	/// <summary>
	/// アニメーション付きのボーンは毎フレーム呼ばないといけないので、この関数を呼ぶ
	/// ※ボーンなしでも、SRT行列に変更が生じたら、この関数を呼んで当たり判定の情報を更新しないといけない
	/// </summary>
	void RefreshCollisionToBone();

	/// <summary>
	/// アニメーションがついていない物は初期化だけ呼べば良いので、この関数を呼ぶ
	/// ※ボーンなしでも、SRT行列に変更が生じたら、RefreshCollisionToBoneを呼んで当たり判定の情報を更新しないといけない
	/// </summary>
	void InitCollisionToModel();

	void ForEachWorldTriangle(const TriangleFunc& func) const override;

private:

	struct CollisionTriangle { Vector3 a, b, c; };

	const FBXModel* model;                     // 持ち主ではないので delete しない
	std::vector<CollisionTriangle> triangles;
	std::vector<Vector3> positions;            // 変形後の頂点（作業用）
};
