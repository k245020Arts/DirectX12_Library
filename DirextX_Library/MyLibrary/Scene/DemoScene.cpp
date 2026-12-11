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
#include "../../Shader/Water/RiverSplash.h"
#include "../Particle/ParticleSystem.h"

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
	ShadowMapCreater::GetInstance()->SetFollowCamera(true);

	player = new FBXModel();

	player->Load(L"data/Walking.fbx", false, true);


	player->LoadAnimation(L"data/Idle.fbx");
	player->LoadAnimation(L"data/Fast Run.fbx");

	player->PlayAnimation(2, true);
	player->SetBlendMode(BlendState::NO_BLEND);
	player->SetAlpha(0.5f);

	// 頂点シェーダーは INSTANCED 版(インスタンスごとのワールド行列を使う)
	grassShader = Shader::Create(L"Shader/Grass/GrassInstancedVertexShader.hlsl", "main", L"Shader/Grass/GrassPixelShader.hlsl", "main");

	Camera3D::GetInstance()->SetNearFar(10.0f, 1000000.0f);

	const int XNUM = 100;
	const int ZNUM = 100;

	grassBatch = std::make_shared<InstanceBatch>(XNUM * ZNUM);

	// 草は、頂点シェーダーで風(15)とプレイヤーとの接触(hitStrength 100)の分だけ動く。
	// その分だけ AABB を広げないと、画面の端で草が早めに消える
	grassBatch->SetBoundsMargin(Vector3(120.0f, 0.0f, 120.0f));

	// モデルの読み込みは1回だけ。EnableInstancing は SetShader より先
	grassRenderer = new FBXModel();
	grassRenderer->EnableInstancing(grassBatch);
	grassRenderer->Load("data/DemoScene/1_Grass.fbx", false, true);
	grassRenderer->SetShader(grassShader);
	grassRenderer->EnableShader(true);
	grassRenderer->SetColor(GREEN);
	grassRenderer->SetGroundShadow(true);
	grassRenderer->SetBlendMode(BlendState::NO_BLEND);
	grassRenderer->SetAlpha(0.5f);

	int drawNum = 0;
	for (int i = 0; i < XNUM; i++)
	{
		for (int j = 0; j < ZNUM; j++)
		{
			DeltaTime::GetInstance()->TimeMeasurementStart();
			Transform t;
			t.position = Vector3(i * 70.0f - 300.0f, 20.0f, j * 70.0f - 300.0f);

			grassPositions.push_back(t.position);
			grassBatch->Add(t);
			drawNum++;
			DeltaTime::GetInstance()->TimeMeasurementFinish("草モデル" + std::to_string(drawNum) + "初期化完了");
		}
	}
	grassShader->SetFloat("hitTime", -10000.0f);
	grassShader->SetFloat("hitRadius", grassCollisionDistance);
	grassShader->SetFloat("hitStrength", 100.0f);

	waterShader = Shader::Create(L"Shader/Water/WaterVertexShader.hlsl", "main",
		L"Shader/Water/WaterPixelShader.hlsl", "main");

	water = new FBXModel();
	water->Load("data/DemoScene/planeNormal3.fbx");              // 頂点が細かく分かれた平面
	water->SetShader(waterShader);
	water->EnableShader(true);
	water->SetBlendMode(BlendState::ALPHA);     // 半透明にする

	water->GetTransform().position = Vector3(-1000.0f, 0.f, 0.f);
	water->GetTransform().rotation = Vector3(0.0f, 0.f, 0.f);
	water->GetTransform().scale = Vector3(1.0f, 1.0f, 1.0f);


	river = new FBXModel();
	river->Load("data/DemoScene/river.fbx");              // 頂点が細かく分かれた平面
	river->SetBlendMode(BlendState::ALPHA);     // 半透明にする
	riverShader = Shader::Create(L"Shader/Water/RiverVertexShader.hlsl", "main", L"Shader/Water/RiverPixelShader.hlsl", "main");
	river->SetShader(riverShader);
	river->EnableShader(true);
	river->SetBlendMode(BlendState::ALPHA);
	river->GetTransform().position = Vector3(-2000.0f, 0.f, 0.f);
	river->GetTransform().rotation = Vector3(0.0f, DirectX::XM_PIDIV2, 0.f);
	river->GetTransform().scale = Vector3(1.0f, 1.0f, 1.0f);

	riverSplash = std::make_unique<RiverSplash>(riverShader);
	waterSplash = std::make_unique<RiverSplash>(waterShader);

	sky = new FBXModel();
	sky->Load("data/sky/SM_SkySphere.fbx", true, true);

	skyShader = Shader::Create(L"Shader/FBXModelShader/UnlitFBXPixelShader.hlsl", "BasicPS_FBX");
	sky->SetShader(skyShader);
	sky->EnableShader(true);
	sky->GetTransform().scale *= 2.0f;

	//testInstance = std::make_shared<InstanceBatch>(100);

	//testInstance->SetBoundsMargin(Vector3(120.0f, 0.0f, 120.0f));

	//// モデルの読み込みは1回だけ。EnableInstancing は SetShader より先
	//testBillBoard = new Billboard();
	//testBillBoard->EnableInstancing(testInstance);
	//testBillBoard->Load("data/textest.png");
	//testBillBoard->SetBillBoardType(false);


	//for (int j = 0; j < 100; j++)
	//{
	//	Transform t;
	//	t.position = Vector3(j * -70.0f - 300.0f, 20.0f, j * -70.0f - 300.0f);
	//	testInstance->Add(t);
	//}

	// 出し続ける炎（Update / Draw は自動）
	auto* fire = new ParticleSystem();
	fire->Load("data/fireSmoke.png", 500);          // 画像と最大数
	fire->GetTransform().position = Vector3(0.0f, 20.0f, 0.0f);
	fire->SetBlendMode(BlendState::ADD);

	auto& e = fire->GetEmitter().GetParticleEmitterSettings();
	e.rate = 300.0f;
	e.speed.minimum = 80.0f * 2.f;
	e.speed.maximum = 150.0f * 2.f;
	e.anglarRoattion.minimum = 10.0f;
	e.anglarRoattion.maximum = 120.0f;
	e.size.maximum = 50.0f * 2.0f;
	e.size.minimum = 40.0f * 2.0f;
	e.startColor = Vector4(1.0f, 0.6f, 0.2f, 1.0f);
	e.endColor = Vector4(1.0f, 0.0f, 0.0f, 0.0f);
	

	

	auto* enagry = new ParticleSystem();
	enagry->Load("data/poison.png", 500);          // 画像と最大数
	enagry->GetTransform().position = Vector3(150.0f, 300.0f, 0.0f);
	enagry->SetBlendMode(BlendState::ADD);

	auto& ee = enagry->GetEmitter().GetParticleEmitterSettings();
	ee.rate = 100.0f;
	ee.speed.minimum = 500.0f;
	ee.speed.maximum = 1000.0f;
	ee.anglarRoattion.minimum = 0.0f;
	ee.anglarRoattion.maximum = 180.0f;
	ee.size.maximum = 50.0f;
	ee.size.minimum = 40.0f;
	ee.startColor = Color::RGBToVector4(PURPLE);
	ee.endColor = Color::RGBToVector4(RED);
	ee.spreadAngle = 180.0f;

	auto* rain = new ParticleSystem();
	rain->Load("data/poison.png", 5000);
	// 発生位置
	rain->GetTransform().position = Vector3(400.0f, 2000.0f, 0.0f);
	// Emitter設定
	auto& emitter = rain->GetEmitter().GetParticleEmitterSettings();
	emitter.rate = 1000.0f;             // 1秒間に20個
	emitter.duration = 0.0f;          // 無制限に発生させる想定
	emitter.shape = ParticleShape::Box;
	emitter.boxHalfSize = Vector3(100.0f, 0.0f, 100.0f);
	emitter.direction = Vector3(0.0f, -1.0f, 0.0f);
	emitter.spreadAngle = 3.0f;
	emitter.speed.minimum = 1500.0f;
	emitter.speed.maximum = 2000.0f;
	emitter.lifeTime.minimum = 2.0f;
	emitter.lifeTime.maximum = 3.0f;
	emitter.size.minimum = 20.0f;
	emitter.size.maximum = 40.0f;
	emitter.startColor = Color::RGBToVector4(WHITE);
	emitter.endColor = Vector4(255.0f,0.0f,0.0f,0.0f);
	// Updater設定
	auto& updater = rain->GetUpdater().GetParticleUpdaterSettings();
	updater.gravity = Vector3(0.0f, -100.0f, 0.0f);
	updater.drag = 0.0f;
	// 描画設定
	rain->SetAutoDestroy(false);
	rain->SetBlendMode(BlendState::ALPHA);

	auto* smoke = new ParticleSystem();
	smoke->Load("data/poison.png", 5000);
	// 発生位置
	smoke->GetTransform().position = Vector3(700.0f, 300.0f, 0.0f);
	// Emitter設定
	auto &emitterSmoke = smoke->GetEmitter().GetParticleEmitterSettings();
	emitterSmoke.rate = 300.0f;             // 1秒間に20個
	emitterSmoke.duration = 0.0f;          // 無制限に発生させる想定
	emitterSmoke.shape = ParticleShape::Box;
	emitterSmoke.boxHalfSize = Vector3(100.0f, 0.0f, 100.0f);
	emitterSmoke.direction = Vector3(0.0f, -1.0f, 0.0f);
	emitterSmoke.spreadAngle = 3.0f;
	emitterSmoke.speed.minimum = 50.0f;
	emitterSmoke.speed.maximum = 100.0f;
	emitterSmoke.lifeTime.minimum = 4.0f;
	emitterSmoke.lifeTime.maximum = 6.0f;
	emitterSmoke.size.minimum = 20.0f;
	emitterSmoke.size.maximum = 40.0f;
	emitterSmoke.startColor = Color::RGBToVector4(PINK);
	emitterSmoke.endColor = Vector4(128, 0.0f, 128.0f, 0.0f);
	// Updater設定
	auto& updaterSmoke = smoke->GetUpdater().GetParticleUpdaterSettings();
	updaterSmoke.gravity = Vector3(0.0f, 0.0f, 0.0f);
	updaterSmoke.drag = 0.0f;
	// 描画設定
	smoke->SetAutoDestroy(false);
	smoke->SetBlendMode(BlendState::ALPHA);
}

DemoScene::~DemoScene()
{

}

void DemoScene::Update()
{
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
	// 時間更新
	grassTime += DeltaTime::GetInstance()->GetDeltaTimeMulTimeScale();

	// 風の時間は常時更新
	grassShader->SetFloat("grassTime", grassTime);

	// プレイヤー座標
	auto& playerPosition = player->GetTransform().position;

	// 草との接触判定
	bool touchingGrass = false;

	for (const Vector3& grassPosition : grassPositions)
	{
		float dx = playerPosition.x - grassPosition.x;
		float dz = playerPosition.z - grassPosition.z;

		float distanceSq = dx * dx + dz * dz;

		if (distanceSq < grassCollisionDistance * grassCollisionDistance)
		{
			touchingGrass = true;
			break;
		}
	}

	// 接触時にシェーダーへ情報を送信
	if (touchingGrass)
	{
		grassHitTime = grassTime;

		grassShader->SetFloat("hitTime", grassHitTime);

		grassShader->SetFloat4("playerPosition", playerPosition.x, playerPosition.y, playerPosition.z, 0.0f);
	}

	isTouchingGrass = touchingGrass;

	waterTime += DeltaTime::GetInstance()->GetDeltaTimeMulTimeScale();
	waterShader->SetFloat("waterTime", waterTime);

	// 毎フレーム
	riverTime += DeltaTime::GetInstance()->GetDeltaTimeMulTimeScale();
	riverShader->SetFloat("riverTime", riverTime);
	riverShader->SetFloat("flowAngle", 90.0f);   // +Z 方向へ流す

	bool inRiver = RiverSplash::IsInStraightRiver(
		river->GetTransform().position,   // 川の中心
		90.0f,                        // シェーダーに渡している flowAngle(度)と同じ値
		1000,                  // 流れの向きの長さの半分
		100.0f,                   // 川幅の半分
		playerPosition,                              // プレイヤーの足元
		river->GetTransform().position.y  // 水面の高さ
	);
	riverSplash->Update(riverTime, player->GetTransform().position, inRiver);

	if (inRiver)
	{
		player->GetTransform().position.z += 1.0f;
		auto* boom = new ParticleSystem();
		boom->Load("data/Brust.png", 100);
		boom->GetTransform().position = playerPosition;

		// Emitter設定
		auto& emitter = boom->GetEmitter().GetParticleEmitterSettings();
		emitter.rate = 0.0f;
		emitter.duration = 0.0f;
		emitter.shape = ParticleShape::Sphere;
		emitter.sphereRadius = 10.0f;
		emitter.direction = Vector3(0.0f, 1.0f, 0.0f);
		emitter.spreadAngle = 80.0f;
		emitter.speed.minimum = 300.0f;
		emitter.speed.maximum = 800.0f;
		emitter.lifeTime.minimum = 0.5f;
		emitter.lifeTime.maximum = 1.5f;
		emitter.size.minimum = 3.0f;
		emitter.size.maximum = 10.0f;
		emitter.startColor = Color::RGBToVector4(SKY_BLUE);
		emitter.endColor = Color::RGBToVector4(SKY_BLUE);

		// Updater設定
		auto& updater = boom->GetUpdater().GetParticleUpdaterSettings();
		updater.gravity = Vector3(0.0f, -800.0f, 0.0f);
		updater.drag = 0.1f;
		// 描画設定
		boom->SetAutoDestroy(true);
		boom->SetBlendMode(BlendState::ADD);
		// 一度に発生
		boom->Burst(100);
	}

	inRiver = RiverSplash::IsInStraightRiver(water->GetTransform().position, 90.0f, 1000, 1000, playerPosition, river->GetTransform().position.y);
	waterSplash->Update(riverTime, player->GetTransform().position, inRiver);

	MoveCamera();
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
