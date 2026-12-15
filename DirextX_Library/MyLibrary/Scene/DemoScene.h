#pragma once
#include <vector>
#include <memory>
#include "../Shader/Shader.h"

class Triangle;
class Triangle3D;
class TriangularPrism;
class Cylinder;
class Box2D;
class Box3D;
class Cicle2D;
class Sphere3D;
class Pixel;
class Line2D;
class Line3D;
class Star2D;
class Texture2D;
class FBXModel;
class Capsule;
class Billboard;
class Shader;
class InstanceBatch;
class RiverSplash;
class Player;
class PolygonCollider;
class ModelCollider;

class DemoScene
{
public:
	DemoScene();
	~DemoScene();

	void Update();
	void Draw();

private:

	// 草は InstanceBatch で、1回の描画にまとめる(FBXModel は1つだけ)
	std::shared_ptr<InstanceBatch> grassBatch;
	FBXModel* grassRenderer = nullptr;
	FBXModel* water = nullptr;
	FBXModel* river = nullptr;
	std::vector<Vector3> grassPositions; // プレイヤーとの接触判定用
	FBXModel* plane;
	Player* player;

	float cameraYaw;
	float cameraPitch;

	void MoveCamera();

	std::shared_ptr<Shader> grassShader;
	std::shared_ptr<Shader> waterShader;
	std::shared_ptr<Shader> riverShader;
	std::shared_ptr<Shader> skyShader;;

	float grassTime = 0.0f;
	float grassHitTime = -10000.0f;
	float grassCollisionDistance = 100.0f;
	bool isTouchingGrass = false;

	float waterTime = 0.0f;
	float riverTime = 0.0f;
	std::unique_ptr<RiverSplash> riverSplash;
	std::unique_ptr<RiverSplash> waterSplash;

	FBXModel* sky;

	Billboard* testBillBoard;
	std::shared_ptr<InstanceBatch> testInstance;

	float counter;

	Box3D* box;
	Box3D* box1;

	std::unique_ptr<PolygonCollider> boxCollider;  // box（地面）用
	std::unique_ptr<PolygonCollider> box1Collider; // box1（壁）用
	std::unique_ptr<ModelCollider> floorCollider; // box1（壁）用
};