#include "DemoScene.h"
#include "../Primitives/Triangle/Triangle.h"
#include "../Primitives/Box/Box2D.h"
#include "../Primitives/CIcle/Cicle2D.h"
#include "../Primitives/Pixel/Pixel.h"
#include "../Primitives/Line/Line2D.h"
#include "../Primitives/Star/Star2D.h"
#include "../Texture/Texture2D.h"
#include "../Time/DeltaTime.h"
#include "../DirectX12Imgui/DirectX12Imgui.h"
#include "../FBXModel/FBXModel.h"
#include "../Primitives/Box/Box3D.h"
#include"../Primitives/CIcle/Sphere3D.h"
#include "../Primitives/Line/Line3D.h"
#include "../Primitives/Triangle/Triangle3D.h"
#include "../Primitives/Triangle/TriangularPrism.h"
#include "../Primitives/Cylinder/Cylinder.h"
#include "../Primitives/Capsule/Capsule.h"
#include "../Camera3D/Camera3D.h"
#include "../Billboard/Billboard.h"
#include "../Input/InputManager.h"
#include <algorithm>
#include "../Animator/Animator.h"
#include "../Shadow/ShadowMapCreater.h"

//#define MAP_IMAGE

DemoScene::DemoScene()
{
	plane = new FBXModel();
	plane->Load("data/planeNormal3.fbx");
	//plane->Load("data/DemoScene/Maps_1_Show.fbx");
	plane->GetTransform().position = Vector3(0.f, 0.f, 0.f);
	plane->GetTransform().rotation = Vector3(0.0f, 0.f, 0.f);
	plane->GetTransform().scale = Vector3(1.0f, 1.0f, 1.0f);
	plane->SetColor(WHITE);
	plane->EnableToSpecularMap(false);

	ShadowMapCreater::GetInstance()->SetUseShadowMap(false, 2048, 2048);
	ShadowMapCreater::GetInstance()->SetFollowCamera(false);

	player = new FBXModel();

	player->Load(L"data/Walking.fbx", false, true);

	player->LoadAnimation(L"data/Idle.fbx");
	player->LoadAnimation(L"data/Fast Run.fbx");

	player->PlayAnimation(2, true);

	grassShader = Shader::Create(L"Shader/Grass/GrassVertexShader.hlsl", "main", L"Shader/Grass/GrassPixelShader.hlsl", "main");

	const int XNUM = 10;
	const int ZNUM = 10;
	for (int i = 0; i < XNUM; i++)
	{
		for (int j = 0; j < ZNUM; j++)
		{
			DeltaTime::GetInstance()->TimeMeasurementStart();
			auto model = new FBXModel();
			model->Load("data/DemoScene/1_Grass.fbx", false, true);

			model->SetShader(grassShader);
			model->EnableShader(true);
			model->SetColor(GREEN);

			model->GetTransform().position = Vector3(i * 70.0f - 300.0f, 20.0f, j * 70.0f - 300.0f);
			model->SetGroundShadow(true);
			grassModel.emplace_back(model);
			DeltaTime::GetInstance()->TimeMeasurementFinish("草モデル" + std::to_string(i * XNUM + j) + "ロード完了");
		}
	}
	grassShader->SetFloat("hitTime", -10000.0f);
	grassShader->SetFloat("hitRadius", grassCollisionDistance);
	grassShader->SetFloat("hitStrength", 100.0f);
	grassShader->SetFloat4("grassWindDirection", grassWindDirection.x, grassWindDirection.y, grassWindDirection.z, 0.0f);


	sky = new FBXModel();
	sky->Load("data/sky/SM_SkySphere.fbx", true, true);


#ifdef MAP_IMAGE

	Box3D* mapBox = new Box3D();

	mapBox->GetTransform().scale = Vector3(5.0f, 1.0f, 50.0f);
	mapBox->GetTransform().position = Vector3(0.0f, -40.0f, 0.0f);
	groundBox3D.emplace_back(mapBox);

	Box3D* mapBox2 = new Box3D();
	mapBox2->GetTransform().scale = Vector3(50.0f, 1.0f, 5.0f);
	mapBox2->GetTransform().position = Vector3(0.0f, -40.0f, 0.0f);
	groundBox3D.emplace_back(mapBox2);

	for (auto* ground : groundBox3D)
	{
		ground->SetColor(BROWN);
	}

	Box3D* taBox = new Box3D();
	taBox->GetTransform().scale = Vector3(10.0f, 1.0f, 10.0f);
	taBox->GetTransform().position = Vector3(800.0f, -40.0f, -800.0f);

	taBox->SetColor(GREEN);

	Triangle3D* moutain = new Triangle3D();
	moutain->SetLength(Vector3(50.0f, 200.0f, 50.0f));
	moutain->SetColor(LIGHT_GREEN);

	const float radius = 7000.0f;
	const int count = 64;

	for (int i = 0; i < count; i++)
	{
		float angle = (2.0f * DirectX::XM_PI * i) / count;

		float x = cosf(angle) * radius;
		float z = sinf(angle) * radius;

		Triangle3D* moutain = new Triangle3D();

		moutain->SetLength(Vector3(2000.0f, 3000.0f, 2000.0f));
		moutain->SetColor(LIGHT_GREEN);

		moutain->GetTransform().position = (Vector3(x, 0.0f, z));
		mountainsTriangle3D.emplace_back(moutain);
	}

	Box3D* riverMap = new Box3D();

	riverMap->GetTransform().scale = Vector3(5.0f, 1.0f, 50.0f);
	riverMap->GetTransform().position = Vector3(-800.0f, -140.0f, 0.0f);

	riverMap->SetColor(LIGHT_BLUE);

	Box3D* doBox = new Box3D();
	doBox->GetTransform().scale = Vector3(10.0f, 1.0f, 10.0f);
	doBox->GetTransform().position = Vector3(800.0f, -40.0f, 800.0f);

	doBox->SetColor(BLACK);

#endif // MAPIMAGE

}

DemoScene::~DemoScene()
{

}

void DemoScene::Update()
{
	Vector3 previousPosition = player->GetTransform().position;

	Matrix matrix = Matrix::Rotation(player->GetTransform().rotation);

	bool isMove = false;
	if (InputManager::GetInstance()->GetKeyInput(KeyCode::W)) {
		isMove = true;
		player->GetTransform().position += matrix.TransformDirection(Vector3(0.0f, 0.0f, 2.0f + speedUP));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::A)) {
		isMove = true;
		player->GetTransform().position += matrix.TransformDirection(Vector3(-2.0f - speedUP, 0.0f, 0.0f));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::S)) {
		isMove = true;
		player->GetTransform().position += matrix.TransformDirection(Vector3(0.0f, 0.0f, -2.0f - speedUP));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::D)) {
		isMove = true;
		player->GetTransform().position += matrix.TransformDirection(Vector3(2.0f + speedUP, 0.0f, 0.0f));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::Left)) {
		player->GetTransform().rotation.y += -0.02f;
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::Right)) {
		player->GetTransform().rotation.y += 0.02f;
	}

	if (isMove) {
		if (InputManager::GetInstance()->GetKeyInput(KeyCode::Shift)) {
			player->PlayAnimation(2, true, 0.2f);
		}
		else {
			player->PlayAnimation(0, true, 0.2f);
		}
	}
	else {
		player->PlayAnimation(1, true, 0.2f);
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::Shift)) {
		speedUP = 2.0f;
	}
	else {
		speedUP = 0.0f;
	}


	// プレイヤーの移動方向を計算
	Vector3 currentPosition = player->GetTransform().position;

	float moveX = currentPosition.x - previousPosition.x;
	float moveZ = currentPosition.z - previousPosition.z;

	float moveLength = sqrtf(moveX * moveX + moveZ * moveZ);

	Vector3 playerMoveDirection = VectorHelper::VOne;
	if (moveLength > 0.001f)
	{
		playerMoveDirection.x = moveX / moveLength;
		playerMoveDirection.y = 0.0f;
		playerMoveDirection.z = moveZ / moveLength;
	}

	// 時間更新
	grassTime += DeltaTime::GetInstance()->GetDeltaTimeMulTimeScale();

	// プレイヤーと草の接触判定
	bool touchingGrass = false;

	for (auto* grass : grassModel)
	{
		const auto& grassPosition = grass->GetTransform().position;

		float dx = currentPosition.x - grassPosition.x;
		float dz = currentPosition.z - grassPosition.z;

		float distanceSq = dx * dx + dz * dz;

		if (distanceSq < grassCollisionDistance * grassCollisionDistance)
		{
			touchingGrass = true;
			break;
		}
	}

	// 草に接触している間は接触時刻を更新
	if (touchingGrass)
	{
		grassHitTime = grassTime;

		
		grassShader->SetFloat("hitTime", grassHitTime);

		grassShader->SetFloat4("playerPosition", currentPosition.x, currentPosition.y, currentPosition.z, 1.0f);

		grassShader->SetFloat4("playerMoveDirection", playerMoveDirection.x, playerMoveDirection.y, playerMoveDirection.z, 0.0f);

	}

	// シェーダーへ情報を送る
	grassShader->SetFloat("grassTime", grassTime);
	grassShader->SetFloat4("grassWindDirection", grassWindDirection.x, grassWindDirection.y, grassWindDirection.z, 0.0f);

	MoveCamera();

	if (ImGui::Begin("Grass Wind Settings"))
	{
		ImGui::DragFloat3("Wind Direction", &grassWindDirection.x, 0.01f);
		ImGui::DragFloat("GrassSpeed", &grassSpeed, 0.1f);
		ImGui::DragFloat("GrassStrength", &grassStrength, 0.1f);
	}
	
	ImGui::End();

	grassShader->SetFloat("grassSpeed", grassSpeed);
	grassShader->SetFloat("grassStrength", grassStrength);
}

void DemoScene::Draw()
{

}

void DemoScene::MoveCamera()
{
	auto* camera = Camera3D::GetInstance();
	auto* input = InputManager::GetInstance();

	Vector3 camPos = camera->GetPosition();
	Vector3 target = camera->GetTarget();

	// カメラから注視点までの距離
	Vector3 toTarget = target - camPos;
	float distance = toTarget.Size();

	// 距離が0だと方向を計算できないため補正
	distance = (std::max)(distance, 0.1f);

	// マウスホイールでズーム
	float wheel = static_cast<float>(input->GetMouseWheelDelta());

	// WM_MOUSEWHEEL の値が120単位の場合
	wheel /= 60.0f;

	const float zoomSpeed = 10.0f;

	if (wheel != 0.0f)
	{
		Vector3 forward = toTarget.Normalize();

		// 注視点に向かって移動
		camPos += forward * (wheel * zoomSpeed);

		// 注視点を通り越さないように距離を制限
		Vector3 remaining = target - camPos;
		float newDistance = remaining.Size();

		if (newDistance < 0.1f)
		{
			camPos = target - forward * 0.1f;
		}

		distance = (target - camPos).Size();
	}

	// 右ボタン：注視点を中心に回転
	if (input->GetMouseInput(MouseCode::Right))
	{
		Vector2 mouseDelta =
			input->GetMouseDeltaPosition();

		const float rotateSpeed = 0.01f;

		cameraYaw += mouseDelta.x * rotateSpeed;
		cameraPitch -= mouseDelta.y * rotateSpeed;

		// 真上・真下での反転を防ぐ
		constexpr float LIMIT =
			DirectX::XM_PIDIV2 - 0.01f;

		cameraPitch = std::clamp(
			cameraPitch, -LIMIT, LIMIT
		);
	}

	// 最新のYaw・Pitchから前方向を再計算
	Vector3 forward;
	forward.x = std::sin(cameraYaw) * std::cos(cameraPitch);
	forward.y = std::sin(cameraPitch);
	forward.z = std::cos(cameraYaw) * std::cos(cameraPitch);

	forward = forward.Normalize();

	// 中ボタン：カメラと注視点を一緒に平行移動
	if (input->GetMouseInput(MouseCode::Middle))
	{
		Vector2 mouseDelta = input->GetMouseDeltaPosition();

		// カメラの右方向
		Vector3 right(std::cos(cameraYaw), 0.0f, -std::sin(cameraYaw));

		// カメラの上方向
		Vector3 up(-std::sin(cameraYaw) * std::sin(cameraPitch), std::cos(cameraPitch), -std::cos(cameraYaw) * std::sin(cameraPitch));

		const float panSpeed = distance * 0.002f;

		Vector3 pan = right * (-mouseDelta.x * panSpeed) + up * (mouseDelta.y * panSpeed);

		camPos += pan;
		target += pan;
	}

	// 注視点を中心にカメラ位置を再計算
	// 回転中は注視点までの距離を維持する
	if (input->GetMouseInput(MouseCode::Right))
	{
		camPos = target - forward * distance;
	}

	camera->SetPosition(camPos);
	camera->SetTarget(target);

}
