#pragma once
#include <vector>
#include "../../Helper/Vector/VectorHelper.h"

class FBXModel;
class PolygonCollider;
class CollisionMesh;

class Player
{
public:
	Player();
	~Player();

	// 入力による移動とアニメーション
	void Update();

	// 重力をかけて、_polygon の上に着地させる。接地していれば true
	bool IsGround(CollisionMesh* _collider);

	bool IsHitGrass(const std::vector<Vector3>& _pos, float _dist);

	Vector3& GetPosition();

private:
	FBXModel* player = nullptr;
	float speedUP = 0.0f;
	float velocityY = 0.0f;
	float gravity = 980.0f;   // 下向きの加速度（1秒あたり）
	bool grounded = false;
	bool fead = false;
	float alphaValue = 1.0f;
};
