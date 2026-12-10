#include "Object3DManager.h"
#include "Object3D.h"
#include "../Camera3D/Camera3D.h"
#include "../Shadow/ShadowCamera.h"
#include "../Shadow/ShadowMap.h"
#include "../Shadow/ShadowMapCreater.h"
#include "../../ImGui/imgui.h"
#include "../FrustumCulling/FrustumCulling.h"

Object3DManager::Object3DManager()
{
	objects = new std::list<Object3D*>;
	objects->clear();
	needSortDraw = false;
	running = nullptr;
	frustumCulling = std::make_unique<FrustumCulling>();
}

Object3DManager::~Object3DManager()
{
	while (objects->size() > 0)
	{
		auto itr = objects->begin();
		if (*itr != nullptr)
		{
			delete* itr;
		}
		objects->erase(itr);
	}
	objects->clear();
	delete objects;
	objects = nullptr;
}

void Object3DManager::Update()
{
	Camera3D::GetInstance()->Update(); //3D描画で使うカメラの更新
	//フラスタムカリング用の処理
	frustumCulling->FrustumPlanes();
	frustumCulling->FrustumCorners();
	// ウィンドウは1回だけ開き、各オブジェクトの項目をその中に並べる
	ImGui::Begin("ShaderEdit");
	for (auto itr = objects->begin(); itr != objects->end(); itr++)
	{
		Object3D* obj = *itr;
		if (obj == nullptr || obj->IsDestory())
			continue;
		obj->ShaderParamSerializeImgui();
	}
	ImGui::End();

	for (auto itr = objects->begin(); itr != objects->end(); itr++)
	{
		Object3D* obj = *itr;
		if (obj == nullptr)
			continue;
		if (not obj->IsDestory())
		{
			running = obj;
			obj->Update();
			obj->VertexMapping(Camera3D::GetInstance());
			running = nullptr;

		}
		if (obj->IsDestory())
		{
			delete obj;
			*itr = nullptr;
		}
	}
	for (auto itr = objects->begin(); itr != objects->end();)
	{
		if (*itr == nullptr)
		{
			itr = objects->erase(itr);
		}
		else
		{
			itr++;
		}
	}
}

void Object3DManager::Draw()
{
	if (needSortDraw)
	{
		objects->sort([](Object3D* a, Object3D* b) {return a->GetDrawOrder() > b->GetDrawOrder(); });
		needSortDraw = false;
	}

	std::vector<Object3D*> transparent;
	//不透明の物を描画してから半透明を描画する
	for (Object3D* obj : *objects)
	{
		if (obj == nullptr || obj->IsDestory())
			continue;
		if (!frustumCulling->isBoxInFrustum(obj->GetWorldBoundingBox())) 
			continue;

		if (obj->IsTransparent()) { 
			transparent.push_back(obj);
			continue;
		}
		obj->Draw();
	}

	const Vector3 cam = Camera3D::GetInstance()->GetPosition();
	auto distSq = [&](Object3D* o)
	{
		const auto& b = o->GetWorldBoundingBox();
		const float dx = (b.min.x + b.max.x) * 0.5f - cam.x;
		const float dy = (b.min.y + b.max.y) * 0.5f - cam.y;
		const float dz = (b.min.z + b.max.z) * 0.5f - cam.z;
		return dx * dx + dy * dy + dz * dz;
	};
	std::stable_sort(transparent.begin(), transparent.end(), [&](Object3D* a, Object3D* b) { return distSq(a) > distSq(b); });  // 遠い順
	//半透明の描画はカメラの遠い順番から順に描画する。
	for (Object3D* obj : transparent)
	{
		if (obj == nullptr || obj->IsDestory())
			continue;
		obj->Draw();
	}
}

void Object3DManager::DrawShadow(const ShadowCamera& _camera, const ShadowMap& _shadowMap)
{
	for (Object3D* obj : *objects)
	{
		if (obj == nullptr || obj->IsDestory())
			continue;

		obj->DrawShadow(_camera,_shadowMap);
	}
}

void Object3DManager::Push(Object3D* _obj)
{
	objects->emplace_back(_obj);
	needSortDraw = true;
}

void Object3DManager::Pop(Object3D* _obj)
{
	assert(running != _obj);

	for (auto itr = objects->begin(); itr != objects->end(); itr++)
	{
		if (*itr == _obj)
		{
			*itr = nullptr;
		}
	}
}

void Object3DManager::DeleteAllObject2D()
{
	assert(running == nullptr);

	for (auto itr = objects->begin(); itr != objects->end(); itr++)
	{
		Object3D* obj = *itr;
		if (not obj->IsDestory())
		{
			delete obj;
			*itr = nullptr;
		}
	}
	for (auto itr = objects->begin(); itr != objects->end();)
	{
		if (*itr == nullptr) {
			itr = objects->erase(itr);
		}
		else
		{
			itr++;
		}
	}
}

void Object3DManager::Detach(Object3D* _obj)
{
	// Update 中のオブジェクト自身は外せない
	assert(running != _obj);

	// Pop と違って要素ごと消すので、nullptr が残らない
	objects->remove(_obj);
}

void Object3DManager::SortByOrder()
{
	needSortDraw = true;
}

const FrustumCulling& Object3DManager::GetFrustumCulling() const
{
	return *frustumCulling;
}
