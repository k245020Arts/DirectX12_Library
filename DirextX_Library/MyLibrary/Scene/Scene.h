#pragma once
#include <vector>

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

struct TTime
{
	float time;
	float speed = 0.2f;
};

/// <summary>
/// 最初の検証用のシーン
/// 自分用なので、画面には表示されない
/// </summary>

class Scene
{
public:
	
	Scene();
	~Scene();
	void Update(); // 更新処理
	void Draw(); // 描画処理
private:

	Triangle* test;
	Triangle* test2;

	Box2D* boxTest;
	Cicle2D* cicleTest;

	std::vector<Pixel*> pixels;

	Line2D* line2D;
	Star2D* star2D;

	float value1;
	float value2;

	float alphaMode;

	Texture2D* texture2D;
	Texture2D* texture2D1;
	Texture2D* mousePointer;
	Texture2D* texture2D3;

	float animationCount;
	int count;

	FBXModel* model;
	FBXModel* model1;
	FBXModel* model2;

	Box3D* box3D;
	Sphere3D* sphere3D;
	Line3D* line3D;
	TriangularPrism* triangle3D;
	Cylinder* cylinder;

	Capsule* capsule;
	Billboard* billboard;

	float cameraAngle = 0.0f;

	float clickTime;

	void MoveCamera();

	float cameraYaw;
	float cameraPitch;

	FBXModel* hand;

	float speedUP;
	int legIK = 0;

	FBXModel* plane;
	Box3D* planeBox;

	FBXModel* rock;
	FBXModel* sky;


	bool firstPersonMode = false;

	FBXModel* pbrSphere;
	FBXModel* hellMeto;


	TTime shaderTime;
};