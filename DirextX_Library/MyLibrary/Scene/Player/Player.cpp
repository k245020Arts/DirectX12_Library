#include "Player.h"
#include "../../FBXModel/FBXModel.h"
#include "../../Input/InputManager.h"
#include "../../Time/DeltaTime.h"
#include "../../Helper/Matrix/MatrixHelper.h"
#include "../../Collision/PolygonCollision.h"
#include "../../Collision/PolygonCollider.h"

Player::Player()
{
	// モデルの更新と描画は Object3DManager が自動で行い、解放もする
	player = new FBXModel();
	player->Load(L"data/Walking.fbx", false, true);
	player->GetTransform().position.y = 200.0f;
	player->GetTransform().position.z = -200.0f;
	player->LoadAnimation(L"data/Idle.fbx");
	player->LoadAnimation(L"data/Fast Run.fbx");
	player->PlayAnimation(2, true);
	player->SetBlendMode(BlendState::NO_BLEND);
	player->SetAlpha(1.0f);
	player->IsDissolveFadeInStart(0.2f);
	player->SetDissolveColor(Color::RGBToVector3(Rgb(138,0,0,255)));
	
	
}

Player::~Player()
{
}

Vector3& Player::GetPosition()
{
	return player->GetTransform().position;
}

void Player::Update()
{
	auto* input = InputManager::GetInstance();

	const bool dash = input->GetKeyInput(KeyCode::Shift);
	speedUP = dash ? 10.0f : 0.0f;
	const float speed = 6.0f + speedUP;

	Matrix matrix = Matrix::Rotation(player->GetTransform().rotation);

	bool isMove = false;
	auto move = [&](const Vector3& direction)
	{
		isMove = true;
		player->GetTransform().position += matrix.TransformDirection(direction);
	};

	if (input->GetKeyInput(KeyCode::W)) move(Vector3(0.0f, 0.0f, speed));
	if (input->GetKeyInput(KeyCode::A)) move(Vector3(-speed, 0.0f, 0.0f));
	if (input->GetKeyInput(KeyCode::S)) move(Vector3(0.0f, 0.0f, -speed));
	if (input->GetKeyInput(KeyCode::D)) move(Vector3(speed, 0.0f, 0.0f));

	if (input->GetKeyInput(KeyCode::Left))  player->GetTransform().rotation.y -= 0.02f;
	if (input->GetKeyInput(KeyCode::Right)) player->GetTransform().rotation.y += 0.02f;

	if (input->GetKeyInput(KeyCode::Enter))
	{
		player->SetAlpha(1.0f);
		fead = true;
		alphaValue = 1.0f;
	}
	
	if (input->GetKeyInput(KeyCode::Space)) player->SetAlpha(1.0f);

	if (isMove) {
		player->PlayAnimation(dash ? 2 : 0, true, 0.2f);
	}
	else {
		player->PlayAnimation(1, true, 0.2f);
	}
	if (input->GetKeyInput(KeyCode::Z)) player->GetTransform().position = Vector3(0, 200, 0);

	/*Camera3D::GetInstance()->SetTarget(player->GetTransform().position);
	Camera3D::GetInstance()->SetPosition(player->GetTransform().position + matrix.TransformDirection(Vector3(0.0f, 600.0f, -800.0f)));*/

	if (fead)
	{
		alphaValue -= DeltaTime::GetInstance()->GetDeltaTimeMulTimeScale();
		if (alphaValue <= 0.0f)
		{
			alphaValue = 0.0f;
			fead = false;
		}
		player->SetAlpha(alphaValue);
	}
}

bool Player::IsGround(CollisionMesh* _collider)
{
	const float deltaTime = DeltaTime::GetInstance()->GetDeltaTimeMulTimeScale();
	velocityY -= gravity * deltaTime;
	const float move = velocityY * deltaTime;   // このフレームの上下の移動量

	const float stepHeight = 30.0f;             // 登れる段差の高さ
	const float snap = grounded ? 5.0f : 0.0f;  // 下り坂で浮かないための吸着幅
	grounded = false;

	Vector3& position = player->GetTransform().position;

	if (velocityY <= 0.0f) // 上昇中は調べない
	{
		const Vector3 origin = position + Vector3(0.0f, stepHeight, 0.0f);
		float distance = 0.0f;

		if (PolygonCollision::Raycast(_collider, origin, Vector3(0.0f, -1.0f, 0.0f),
			stepHeight - move + snap, distance))
		{
			position.y = origin.y - distance; // 地面の高さに合わせる
			velocityY = 0.0f;
			grounded = true;
		}
	}

	if (!grounded)
	{
		position.y += move;
	}

	return grounded;
}

bool Player::IsHitGrass(const std::vector<Vector3>& _pos, float _dist)
{
	const Vector3& position = player->GetTransform().position;

	for (const Vector3& grassPosition : _pos)
	{
		const float dx = position.x - grassPosition.x;
		const float dz = position.z - grassPosition.z;

		if (dx * dx + dz * dz < _dist * _dist)
		{
			return true;
		}
	}
	return false;
}
