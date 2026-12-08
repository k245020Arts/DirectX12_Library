#pragma once
#include <memory>
#include <vector>
#include <cmath>
#include "../Shader/Shader.h"
#include "../Helper/Helper.h"

// ============================================================================
//  RiverSplash : 川のシェーダー(RiverPixelShader / RiverVertexShader)に、水しぶきの発生位置を渡す
//
//  使い方
//    // 作る(川の Shader を渡す)
//    riverSplash = std::make_unique<RiverSplash>(riverShader);
//
//    // 毎フレーム(riverTime は、riverShader->SetFloat("riverTime", ...) に渡しているものと同じ)
//    riverShader->SetFloat("riverTime", riverTime);
//    riverSplash->Update(riverTime, player->GetTransform().position, inRiver);
//
//  ・水に入ったとき、水の中を歩いているとき(StepDistance ごと)、水から出たときに、水しぶきを出す
//  ・同時に出せるのは 8 個まで(古いものから上書きされる)
//  ・物を水に落としたときなど、任意の場所には Emit を呼ぶ
// ============================================================================
class RiverSplash
{
public:
	static constexpr int MaxSplashes = 8; // RiverCommon.hlsli の splashes[8] と同じ

	struct Settings
	{
		float stepDistance = 20.0f;   // 水の中を歩くとき、何ユニット動くごとに水しぶきを出すか
		float enterStrength = 1.0f;   // 水に入ったときの強さ(0〜1)
		float walkStrength = 0.5f;    // 水の中を歩いているときの強さ
		float exitStrength = 0.6f;    // 水から出たときの強さ
	};

	explicit RiverSplash(std::shared_ptr<Shader> _shader)
		: shader(std::move(_shader))
	{
		for (auto& s : slots)
		{
			s.start = -1000.0f; // 使っていない(強さも 0)
			s.strength = 0.0f;
		}
		Upload();
	}

	Settings& GetSettings() { return settings; }

	// _time     : riverTime(シェーダーに渡している、川の経過時間)
	// _position : プレイヤーなどの足元の位置
	// _inWater  : 今、水に触れているか(呼び出し側で判定する)
	void Update(float _time, const Vector3& _position, bool _inWater)
	{
		if (_inWater && !wasInWater)
		{
			Emit(_time, _position.x, _position.z, settings.enterStrength);
			lastX = _position.x;
			lastZ = _position.z;
		}
		else if (_inWater)
		{
			const float dx = _position.x - lastX;
			const float dz = _position.z - lastZ;
			if (dx * dx + dz * dz >= settings.stepDistance * settings.stepDistance)
			{
				Emit(_time, _position.x, _position.z, settings.walkStrength);
				lastX = _position.x;
				lastZ = _position.z;
			}
		}
		else if (!_inWater && wasInWater)
		{
			Emit(_time, _position.x, _position.z, settings.exitStrength);
		}

		wasInWater = _inWater;
	}

	// 任意の場所に、水しぶきを1つ出す
	void Emit(float _time, float _x, float _z, float _strength)
	{
		Slot& s = slots[next];
		s.x = _x;
		s.z = _z;
		s.start = _time;
		s.strength = _strength;

		next = (next + 1) % MaxSplashes;
		Upload();
	}

	// 点 _p が、折れ線(川の中心線) _centerline から _halfWidth 以内にあるか(XZ 平面で見る)。
	// 曲がった川で「水の中にいるか」を調べるのに使える
	static bool IsNearPolyline(const std::vector<Vector3>& _centerline, float _halfWidth, const Vector3& _p)
	{
		const float limitSq = _halfWidth * _halfWidth;

		for (size_t i = 0; i + 1 < _centerline.size(); ++i)
		{
			const float ax = _centerline[i].x;
			const float az = _centerline[i].z;
			const float bx = _centerline[i + 1].x;
			const float bz = _centerline[i + 1].z;

			const float abx = bx - ax;
			const float abz = bz - az;
			const float lenSq = abx * abx + abz * abz;

			float t = 0.0f;
			if (lenSq > 0.0f)
			{
				t = ((_p.x - ax) * abx + (_p.z - az) * abz) / lenSq;
				t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
			}

			const float cx = ax + abx * t - _p.x;
			const float cz = az + abz * t - _p.z;
			if (cx * cx + cz * cz <= limitSq)
			{
				return true;
			}
		}
		return false;
	}

	// まっすぐな川用。点 _p が、川の中(水に触れている高さ)にあるか。
	//   川は、_center を中心にした長方形で、長い辺が流れる向き(_flowAngleDeg。シェーダーの flowAngle と同じ)に沿う。
	//   _halfLength : 流れの向きの、半分の長さ / _halfWidth : 川幅の半分(どちらもワールド単位)
	//   _waterLevel : 水面の高さ / _footMargin : 足が水面より何ユニット上までなら「触れている」とするか
	//   _p は、プレイヤーの足元の位置(y が、足の高さ)
	static bool IsInStraightRiver(const Vector3& _center, float _flowAngleDeg, float _halfLength, float _halfWidth,
		const Vector3& _p, float _waterLevel, float _footMargin = 5.0f)
	{
		if (_p.y > _waterLevel + _footMargin)
		{
			return false; // 水面より高い(ジャンプ中、岸の上など)
		}

		const float rad = _flowAngleDeg * 3.14159265f / 180.0f;
		const float fx = std::cos(rad); // 流れの向き(シェーダーの FlowDirection と同じ)
		const float fz = std::sin(rad);

		const float dx = _p.x - _center.x;
		const float dz = _p.z - _center.z;

		const float along = dx * fx + dz * fz;   // 流れに沿った距離
		const float across = -dx * fz + dz * fx; // 流れに直角な距離

		return std::fabs(along) <= _halfLength && std::fabs(across) <= _halfWidth;
	}

private:
	// HLSL の float4 splashes[8] と同じ並び(x, z, 開始時刻, 強さ)
	struct Slot
	{
		float x = 0.0f;
		float z = 0.0f;
		float start = -1000.0f;
		float strength = 0.0f;
	};

	void Upload()
	{
		if (shader)
		{
			shader->SetRaw("splashes", slots, sizeof(slots));
		}
	}

	std::shared_ptr<Shader> shader;
	Settings settings;

	Slot slots[MaxSplashes];
	int next = 0;

	bool wasInWater = false;
	float lastX = 0.0f;
	float lastZ = 0.0f;
};
