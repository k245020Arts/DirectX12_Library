#pragma once
#include <vector>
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

class DemoScene
{
public:
	DemoScene();
	~DemoScene();

	void Update();
	void Draw();

private:

	std::vector<FBXModel*> grassModel;
	FBXModel* plane;
	FBXModel* player;

	float speedUP;
	float cameraYaw;
	float cameraPitch;

	void MoveCamera();

	std::shared_ptr<Shader> grassShader;

	float grassTime = 0.0f;
	float grassHitTime = -10000.0f;
	float grassCollisionDistance = 100.0f;
	bool isTouchingGrass = false;
};