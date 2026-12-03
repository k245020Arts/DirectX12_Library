//#define ORIGINAL_MOUSE_POINTER
static const float CLICK_TIME = 0.2f;
#include "Scene.h"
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


//#define ON2D
//#define ON3D
#define MODEL

float lightRotation = 0.0f;;
std::shared_ptr<Shader> hellMetoShader;

Scene::Scene()
{
#ifdef ON2D
	test = new Triangle();
	test->GetTransform().position = Vector3(800.0f, 200.0f, 0.0f);

	test2 = new Triangle();
	test2->GetTransform().position = Vector3(0.0f, 0.0f, 0.0f);

	boxTest = new Box2D();
	boxTest->GetTransform().position = Vector3(400.0f, 200.0f, 0.0f);

	cicleTest = new Cicle2D();
	cicleTest->GetTransform().position = Vector3(600.0f, 200.0f, 0.0f);

	for (int i = 0; i < 5; i++) {
		Pixel* pixel = new Pixel();
		pixel->GetTransform().position = Vector3((float)i, 200.0f, 0.0f);
		pixels.emplace_back(pixel);
	}

	line2D = new Line2D();
	line2D->GetTransform().position = Vector3(0, 200, 0);

	star2D = new Star2D();
	star2D->GetTransform().position = Vector3(200, 100, 0);
	star2D->SetFill(true);
	cicleTest->SetBlendMode(BlendState::NO_BLEND);
	line2D->SetColor(BLUE);

	/*Star2D* star2D2 = new Star2D();
	star2D->GetTransform().position = Vector3(350, 200, 0);
	star2D2->SetDrawOrder(10);*/

	/*texture2D = new Texture2D();
	texture2D->Load("data/f002.png");
	texture2D->GetTransform().position = Vector3(500, 200, 0);

	texture2D1 = new Texture2D();
	texture2D1->Load("data/f002.png");
	texture2D1->GetTransform().position = Vector3(700, 200, 0);

	texture2D->SetBlendMode(BlendState::ALPHA);
	texture2D->SetAlpha(0.01f);*/

	texture2D1 = new Texture2D();
	auto texresult = texture2D1->Load("data/textest.png");

	texture2D1->GetTransform().position = Vector3(1000, 200, 0);
	//texture2D1->SetSize(256, 256);
	//texture2D1->SetRect(Vector4(0.0f, 0.0f, 128.0f, 128.0f));
	//texture2D1->SetFlipX(false);
	//texture2D1->SetFlipY(true);

	texture2D3 = new Texture2D();
	texture2D3->Load("data/animation2.png");
	texture2D3->GetTransform().position = Vector3(400, 400, 0);
	texture2D3->SetRect(Vector4(0.0f, 0.0f, 240.0f, 240.0f));
	texture2D3->SetColor(GOLD);
#endif // ON2D

#ifdef MODEL
	DeltaTime::GetInstance()->TimeMeasurementStart();
	//L"data/Alicia/FBX/Alicia_solid_Unity.FBX"
	/*texture2D1 = new Texture2D();
	auto texresult = texture2D1->Load("data/textest.png");

	texture2D1->GetTransform().position = Vector3(1000, 200, 0);*/

	model = new FBXModel();
	
	model->Load(L"data/Walking.fbx", false, true);
	

	model->LoadAnimation(L"data/Idle.fbx");
	model->LoadAnimation(L"data/Fast Run.fbx");
	

	model->PlayAnimation(2, true);
	//Ch34_nonPBR
	//Walking
	//Sword And Shield Attack

	model1 = new FBXModel();
	model1->Load(L"data/Walking.fbx", false, true);
	model1->LoadAnimation(L"data/Defender.fbx");
	model1->LoadAnimation(L"data/Shopping Cart Dance.fbx");

	model1->PlayAnimation(1, false);

	model1->GetTransform().position.x += 150.0f;

	model2 = new FBXModel();
	auto result = model2->Load(L"data/Dragon 2.5_fbx.fbx", false, true);

	if (!result.IsSuccess()) {
		int errorHandle = static_cast<int>(result.GetErrorCode());
		std::string code = std::to_string(errorHandle);
		assert(false && code.c_str());
	}

	model2->GetTransform().position.x -= 150.0f;

	hand = new FBXModel();

	//hand->Load("data/Sword.fbx");
	hand->Load("data/motion.fbx", false, true);

	// キャラクターの右手に取り付ける
	hand->AttachToNode(model, L"mixamorig:LeftHand");

	// 手のノードから見たオフセット（握りの位置・向きの調整）
	//hand->GetTransform().position = Vector3(63.3f, -76.08f, 41.305f);
	hand->GetTransform().position = Vector3(0.0f, -0.0f, 0.0f);
	hand->GetTransform().rotation = Vector3(0.0f, 0.0f, 0.0f);
	hand->GetTransform().scale = Vector3(1.0f, 1.0f, 1.0f);

	// 腕や脚（TwoBone）
	legIK = model->AddIK(L"leftLeg", IKSolverType::TwoBone,
		{ L"mixamorig:LeftUpLeg", L"mixamorig:LeftLeg", L"mixamorig:LeftFoot" });

	model->SetIKTarget(legIK, Vector3(100, 0, 50), 1.0f);    // ワールド座標の目標へ
	model->SetIKPole(legIK, Vector3(100, 50, 200));          // 膝を向ける側（任意）
	model->SetIKWeight(legIK, 0.0f);                          // FKのままへ戻す

	// 首や尻尾（CCD）
	//int tailIK = model->AddIK(L"tail", IKSolverType::CCD, { L"tail_1", L"tail_2", L"tail_3", L"tail_4" });
	//model->SetIKTargetNode(tailIK, L"IK_Target_Kopf", 1.0f);  // 別のノードの位置を目標に
	//model->GetIK(tailIK)->iterations = 15;                    // 細かい設定

	// 蝶番の制限（例: 膝）
	model->SetIKHinge(legIK, 1, Vector3(1, 0, 0), 0.0f, DirectX::XMConvertToRadians(130.0f));

	//Light::GetInstance()->AddLight(LightData::SetDirectionalLightData(Vector3(0.0f, 1.0f, 0.0f), 1.0f, Color::RGBToVector3(WHITE)));
	//Light::GetInstance()->AddLight(LightData::SetDirectionalLightData(Vector3(0.0f, 0.0f, 1.0f), 1.0f, Color::RGBToVector3(WHITE)));

	model->SetBlendMode(BlendState::NO_BLEND);
	model->SetAlpha(0.5f);

	plane = new FBXModel();
	plane->Load("data/planeNormal3.fbx");
	plane->GetTransform().position = Vector3(0.f, 0.f, 0.f);
	plane->GetTransform().rotation = Vector3(0.0f, 0.f, 0.f);
	plane->GetTransform().scale = Vector3(1.0f, 1.0f, 1.0f);
	plane->SetColor(WHITE);
	plane->EnableToSpecularMap(true);

	ShadowMapCreater::GetInstance()->SetUseShadowMap(true, 2048, 2048);
	ShadowMapCreater::GetInstance()->SetFollowCamera(true);

	rock = new FBXModel();
	rock->Load("data/test/Island_Wall_04_low.fbx", false, true);
	rock->GetTransform().position = Vector3(0.f, 100.0f, 0.f);
	rock->GetTransform().rotation = Vector3(0.0f, 0.f, 0.f);
	rock->GetTransform().scale = Vector3(1.f, 1.f, 1.f);

	pbrSphere = new FBXModel();
	pbrSphere->Load("data/PBRSphere.fbx");
	pbrSphere->GetTransform().position = Vector3(-100.0f, 200.0f, -200.0f);

	hellMeto = new FBXModel();
	hellMeto->Load("data/Test/HellMeto.fbx", false, true);
	hellMetoShader = Shader::Create(L"Shader/HellMetoPixelShader.hlsl","main");
	hellMeto->SetShader(hellMetoShader);
	hellMeto->EnableShader(true);
	//hellMetoShader->CreateConstantBuffer<TTime>();

	hellMetoShader->SetFloat("time", 0.5f);
	hellMetoShader->SetFloat("speed", 0.1f);
	
	model->SetShader(hellMetoShader);
	model->EnableShader(true);

	hellMeto->GetTransform().position = Vector3(200.0f, 200.0f, -200.0f);

	sky = new FBXModel();
	sky->Load("data/sky/SM_SkySphere.fbx", true, true);

	DeltaTime::GetInstance()->TimeMeasurementFinish("10体合計ロード時間");
#endif // MODEL

	Light::GetInstance()->AddLight(LightData::SetSpotLightData(Vector3(0, 100.0f, 0),Vector3(0,-1,0), 3.0f, Color::RGBToVector3(GOLD), 1000.0f,10.0f,12.0f));
	Light::GetInstance()->AddLight(LightData::SetDirectionalLightData(Vector3(0,0,-1),1.0f,Color::RGBToVector3(WHITE)));
	/*Light::GetInstance()->AddLight(LightData::SetSpotLightData(Vector3(-200.0f, 250.0f, -300.0f), Vector3(0, -1, 0), 3.0f, Color::RGBToVector3(GRAY), 1000.0f, 0.0f, 120.0f));
	Light::GetInstance()->AddLight(LightData::SetSpotLightData(Vector3(100.0f, 250.0f, -100.0f), Vector3(0, -1, 0), 3.0f, Color::RGBToVector3(GREEN), 1000.0f, 30.0f, 90.0f));
	Light::GetInstance()->AddLight(LightData::SetSpotLightData(Vector3(0.0f, 250.0f, 100.0f), Vector3(0, -1, 0), 3.0f, Color::RGBToVector3(BLUE), 1000.0f, 0.0f, 180.0f));
	Light::GetInstance()->AddLight(LightData::SetSpotLightData(Vector3(100.0f, 200.0f,200.0f), Vector3(0, -1, 0), 3.0f, Color::RGBToVector3(RED), 1000.0f, 40.0f, 150.0f));
	Light::GetInstance()->AddLight(LightData::SetSpotLightData(Vector3(200.0f, 150.0f, 0.0f), Vector3(0, -1, 0), 3.0f, Color::RGBToVector3(SAKURA), 1000.0f, 50.0f, 80.0f));
	Light::GetInstance()->AddLight(LightData::SetSpotLightData(Vector3(300.0f, 100.0f, 100.0f), Vector3(0, -1, 0), 3.0f, Color::RGBToVector3(SILVER), 1000.0f, 10.0f, 20.0f));*/
	//Light::GetInstance()->SetIntensity(0, 1.0f);
#ifdef ORIGINAL_MOUSE_POINTER
	clickTime = 0.0f;
	mousePointer = new Texture2D();
	mousePointer->GetTransform().scale = Vector3(0.4f, 0.4f, 0.4f);
	mousePointer->Load("data/mousePointer.png");
	mousePointer->GetTransform().position = Vector3(200, 200, 0);
	mousePointer->SetRect(Vector4(0.0f, 0.0f, 96.2f, 120.3f));
	InputManager::GetInstance()->SetMouseDraw(false);
#endif

#ifdef ON3D
	sphere3D = new Sphere3D();
	sphere3D->GetTransform().position = Vector3(0.0f, 0.0f, 0.0f);
	sphere3D->SetSphereParam(Sphere3D::SphereParam(50.0f));
	sphere3D->SetFill(true);

	box3D = new Box3D();
	box3D->GetTransform().position = Vector3(-100.0f, 0.0f, 0.0f);
	box3D->SetLength(Vector3(200.0f, 200.0f, 50.0f));
	box3D->SetFill(true);

	line3D = new Line3D();
	line3D->GetTransform().position = Vector3(0.0f, 0.0f, 0.0f);
	line3D->SetStartAndEnd(Vector3(100, 100, 500), Vector3(200, 200, -500));

	triangle3D = new TriangularPrism();

	triangle3D->GetTransform().position = Vector3(150.0f, 0.0f, 0.0f);
	triangle3D->SetLength(Vector3(120.0f, 200.0f, 150.0f));
	triangle3D->SetFill(true);

	cylinder = new Cylinder();

	cylinder->GetTransform().position = Vector3(-170.0f, 0.0f, 150.0f);
	cylinder->SetCylinderParam(Cylinder::CylinderParam(50.0f, 200.0f));
	cylinder->SetFill(true);

	capsule = new Capsule();

	capsule->GetTransform().position = Vector3(170.0f, 0.0f, 150.0f);
	capsule->SetCapsuleParam(Capsule::CapsuleParam(20, 10, 20, 100));
	capsule->SetColor(ORANGE);

	capsule->SetAlpha(0.01f);
	capsule->SetBlendMode(BlendState::NO_BLEND);
	capsule->SetFill(true);

	billboard = new Billboard();
	billboard->Load("data/textest.png");
	billboard->GetTransform().position = Vector3(170.0f, 50.0f, 250.0f);
	billboard->SetRectUV(Vector4(0.0f, 0.0f, 0.5f, 0.5f));
	billboard->SetBillBoardType(false);

	planeBox = new Box3D();

	planeBox->GetTransform().scale = Vector3(10.0f, 0.1f, 10.0f);
	planeBox->GetTransform().position = Vector3(0.0f, -50.0f, 0.0f);
	planeBox->SetColor(WHITE);

	ShadowMapCreater::GetInstance()->SetUseShadowMap(true, 2048, 2048);
	ShadowMapCreater::GetInstance()->SetFollowCamera(true);

#endif // ON3D

	
}

Scene::~Scene()
{
	/*delete model;*/
	/*delete box3D;
	delete sphere3D;
	delete line3D;
	delete triangle3D;
	delete cylinder;
	delete capsule;
	delete billboard;*/
	/*delete test;
	delete test2;
	delete boxTest;
	delete cicleTest;

	for (int i = 0; i < 5; i++) {
		delete pixels[i];
	}
	pixels.clear();

	delete line2D;
	delete star2D;*/
}

//#define CAMERA_TEST
void Scene::Update()
{
#ifdef  ON2D
	value1 = 50;
	value2 = 100;
	cicleTest->SetRadius(value1);

	alphaMode += 0.001f;
	cicleTest->SetAlpha(alphaMode);

	//texture2D2->GetTransform().position.y += 1.0f;

	const int animationSize = 240;

	animationCount += DeltaTime::GetInstance()->GetDeltaTimeMulTimeScale();
	if (animationCount >= 0.2f) {
		texture2D3->SetRect(Vector4(count * (float)animationSize, 0.0f, animationSize, animationSize));
		animationCount = 0.0f;
		count++;
		if (count >= 10) {
			count = 0;
		}
	}

	/*texture2D1->GetTransform().rotation.z += 0.02f;
	texture2D->GetTransform().rotation.z += 0.01f;*/
#endif //  ON2D

#ifdef MODEL

#ifdef IMGUI
	static float targetIK[3] = { 100.0f, 150.0f, 50.0f };
	static float weight = 0.0f;

	ImGui::Begin("IK");
	ImGui::SliderFloat3("target", targetIK, -300.0f, 300.0f);
	ImGui::SliderFloat("weight", &weight, 0.0f, 1.0f);

	ImGui::SliderFloat3("hand", &hand->GetTransform().position.x, -300.0f, 300.0f);
	ImGui::End();

	ImGui::Begin("cameraMode");
	if (ImGui::Checkbox("modeChange", &firstPersonMode))
	{
		
	}
	hellMetoShader->DrawImgui("speed");
	ImGui::End();

	model->SetIKTarget(legIK, Vector3(targetIK[0], targetIK[1], targetIK[2]), weight);
#endif //IMGUI

	//model->SetIKHinge(legIK, 1, Vector3(1, 0, 0), 0.0f, DirectX::XMConvertToRadians(130.0f));
	/*model->GetTransform().rotation.y += 0.007f;
	model1->GetTransform().rotation.y += 0.005f;*/
	model2->GetTransform().rotation.y += 0.003f;
	//model->Update();

	if (!model1->GetAnimationPlaying())
	{
		if (model1->GetAnimationIndex() == 1) {
			model1->PlayAnimation(2, false,2.0f);
		}
		else {
			model1->PlayAnimation(1, false, 2.0f);
		}
	}

	if (!model->GetAnimationPlaying())
	{
		if (model->GetAnimationIndex() == 0) {
			model->PlayAnimation(2, false);
		}
		else {
			model->PlayAnimation(0, false);
		}
	}

	Matrix matrix = Matrix::Rotation(model->GetTransform().rotation);

	bool isMove = false;
	if (InputManager::GetInstance()->GetKeyInput(KeyCode::W)) {
		isMove = true;
		model->GetTransform().position += matrix.TransformDirection(Vector3(0.0f, 0.0f, 2.0f + speedUP));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::A)) {
		isMove = true;
		model->GetTransform().position += matrix.TransformDirection(Vector3(-2.0f - speedUP, 0.0f, 0.0f));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::S)) {
		isMove = true;
		model->GetTransform().position += matrix.TransformDirection(Vector3(0.0f, 0.0f, -2.0f - speedUP));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::D)) {
		isMove = true;
		model->GetTransform().position += matrix.TransformDirection(Vector3(2.0f + speedUP, 0.0f, 0.0f));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::Left)) {
		model->GetTransform().rotation.y += -0.02f;
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::Right)) {
		model->GetTransform().rotation.y += 0.02f;
	}

	if (isMove) {
		if (InputManager::GetInstance()->GetKeyInput(KeyCode::Shift)) {
			model->PlayAnimation(2, true,0.2f);
		}
		else {
			model->PlayAnimation(0, true, 0.2f);
		}
	}
	else {
		model->PlayAnimation(1, true, 0.2f);
	}
	
	if (InputManager::GetInstance()->GetKeyInput(KeyCode::Shift)) {
		speedUP = 2.0f;
	}
	else {
		speedUP = 0.0f;
	}

	Light::GetInstance()->SetPosition(1, model->GetTransform().position + Vector3(0,100,0));

	/*Camera3D::GetInstance()->SetTarget(model->GetTransform().position);
	Camera3D::GetInstance()->SetPosition(model->GetTransform().position + matrix.TransformDirection(Vector3(0.0f,600.0f,-200.0f)));*/

#endif // MODEL
	//box3D->Update();
	

	//box3D->GetTransform().position.z += InputManager::GetInstance()->GetMouseWheelDelta();
#ifdef ON3D
	box3D->GetTransform().rotation.y += 0.01f;

	

	//sphere3D->Update();
	//sphere3D->GetTransform().rotation.x += 0.01f;
	
	//line3D->Update();

	//triangle3D->Update();
	if (InputManager::GetInstance()->GetKeyInput(KeyCode::W)) {
		triangle3D->GetTransform().rotation.y += 0.01f;
	}
	

	//cylinder->Update();
	cylinder->GetTransform().rotation.y += 0.01f;

	//capsule->Update();
	capsule->GetTransform().rotation.y += 0.01f;

	billboard->GetTransform().rotation.y -= 0.01f;
	/*Camera3D::GetInstance()->SetTarget(billboard->GetTransform().position);
	Vector3 nowpos = Camera3D::GetInstance()->GetPosition();
	Vector3 finalPos = Vector3(nowpos.x + -5.0f, nowpos.y, nowpos.z - 1.0f);
	Camera3D::GetInstance()->SetPosition(finalPos);*/

	Matrix matrix = Matrix::Rotation(sphere3D->GetTransform().rotation);

	bool isMove = false;
	if (InputManager::GetInstance()->GetKeyInput(KeyCode::W)) {
		isMove = true;
		sphere3D->GetTransform().position += matrix.TransformDirection(Vector3(0.0f, 0.0f, 2.0f + speedUP));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::A)) {
		isMove = true;
		sphere3D->GetTransform().position += matrix.TransformDirection(Vector3(-2.0f - speedUP, 0.0f, 0.0f));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::S)) {
		isMove = true;
		sphere3D->GetTransform().position += matrix.TransformDirection(Vector3(0.0f, 0.0f, -2.0f - speedUP));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::D)) {
		isMove = true;
		sphere3D->GetTransform().position += matrix.TransformDirection(Vector3(2.0f + speedUP, 0.0f, 0.0f));
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::Left)) {
		sphere3D->GetTransform().rotation.y += -0.02f;
	}

	if (InputManager::GetInstance()->GetKeyInput(KeyCode::Right)) {
		sphere3D->GetTransform().rotation.y += 0.02f;
	}

#endif

	shaderTime.time += DeltaTime::GetInstance()->GetDeltaTimeMulTimeScale();
	//hellMetoShader->SetConstant(shaderTime);

	hellMetoShader->SetFloat("time", shaderTime.time);
	//hellMetoShader->SetFloat("speed", shaderTime.speed);
	
	MoveCamera();

	/*bool rightPut = static_cast<float>(InputManager::GetInstance()->GetMouseInput(MouseCode::Right));

	float put = 0.0f;
	if (rightPut)
	{
		put += 0.05f;
	}

	bool leftPut = static_cast<float>(InputManager::GetInstance()->GetMouseInput(MouseCode::Left));

	if (leftPut)
	{
		put -= 0.05f;
	}

	Light::GetInstance()->SetColor(Light::GetInstance()->GetLightData().color + Vector3(put));*/

#ifdef CAMERA_TEST

	auto* camera = Camera3D::GetInstance();

	// ビルボードを注視する
	Vector3 target = billboard->GetTransform().position;
	camera->SetTarget(target);

	// 回転速度（1秒で1周）
	constexpr float ROTATION_SPEED =
		DirectX::XM_2PI / 6.0f; // 3秒で1周

	// 経過時間を渡せるなら deltaTime を使う
	cameraAngle += ROTATION_SPEED * DeltaTime::GetInstance()->GetDeltaTime();

	// 1周したら角度を戻す
	if (cameraAngle >= DirectX::XM_2PI)
	{
		cameraAngle -= DirectX::XM_2PI;
	}

	// 注視点からの距離
	constexpr float RADIUS = 100.0f;
	constexpr float HEIGHT = 50.0f;

	const Vector3 nowPos = { 0.0f, 150.0f, -200.0f };

	// 円軌道上のカメラ位置（左手座標系でもこの位置計算でOK）
	Vector3 finalPos(
		nowPos.x + std::sin(cameraAngle) * RADIUS,
		nowPos.y + HEIGHT,
		nowPos.z - std::cos(cameraAngle) * RADIUS
	);
	 //std::sin(cameraAngle) * RADIUS,
	camera->SetPosition(finalPos);

#endif // CAMERA_TEST
#ifdef ORIGINAL_MOUSE_POINTER

	Vector2 mousePos = InputManager::GetInstance()->GetMousePosition();

	mousePointer->GetTransform().position.x = mousePos.x;
	mousePointer->GetTransform().position.y = mousePos.y;

	if (clickTime > 0.0f) {
		clickTime -= DeltaTime::GetInstance()->GetDeltaTime();
		mousePointer->SetRect(Vector4(0.0f, 120.3f, 96.2f, 120.3f));
	}
	else {
		mousePointer->SetRect(Vector4(0.0f, 0.0f, 96.2f, 120.3f));
		if (InputManager::GetInstance()->GetMouseInputDown(MouseCode::Left)){
			clickTime = CLICK_TIME;
		}
	}
#endif

#ifdef IMGUI

	// デモウィンドウの表示フラグ（static変数で状態を保持）
	static bool show_demo_window = false;

	// 1. フラグがtrueの場合のみ、公式のデモウィンドウを表示
	// 引数にアドレスを渡すことで、ウィンドウ右上か右下の「×」ボタンを押したときに自動でフラグがfalseになります
	if (show_demo_window)
	{
		ImGui::ShowDemoWindow(&show_demo_window);
	}

	// 2. 自作のコントロール用ウィンドウ（デモの開閉テスト用）
	ImGui::Begin("Control Panel"); // ウィンドウの開始

	ImGui::Text("Dear ImGui Demo Controller");

	// チェックボックスでデモウィンドウの表示/非表示を切り替え
	ImGui::Checkbox("Show ImGui Demo Window", &show_demo_window);

	ImGui::End(); // ウィンドウの終了
#endif // IMGUI

	//lightRotation += 0.1f;
	//Light::GetInstance()->SetLightData(1,LightData(Vector3(0.0f, lightRotation, 0.0f), 1.0f, Color::RGBToVector3(WHITE)));
}

void Scene::Draw()
{
	/*model->Draw();*/
	//box3D->Draw();
	//sphere3D->Draw();
	//line3D->Draw();

	//triangle3D->Draw();
	//cylinder->Draw();

	//capsule->Draw();
}

void Scene::MoveCamera()
{
	if (!firstPersonMode) {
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
	else {

	}
	
}
