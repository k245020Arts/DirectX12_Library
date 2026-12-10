#pragma once
#include "../Helper/Helper.h"

struct Particle
{
	Vector3 position;
	Vector3 velocity;

	float age = 0.0f; //生成されてから何秒立っているか
	float lifeTime = 1.0f; //寿命(秒単位)

	float startSize = 10.0f; //大きさ
	float endSize = 10.0f;
	float size = 10.0f; //現在の大きさ

	float rotation = 0.0f; //回転 ラジアン単位;
	float anglarVelocity = 0.0f;

	Vector4 startColor = Vector4(1.0f,1.0f,1.0f,1.0f);
	Vector4 endColor = Vector4(1.0f, 1.0f, 1.0f, 1.0f);
	Vector4 color = Vector4(1.0f, 1.0f, 1.0f, 1.0f);

	uint32_t frame = 0;
	float LifeRate() { return lifeTime > 0.0f ? age / lifeTime : 1.0f; };

};