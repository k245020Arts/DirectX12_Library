#pragma once
#include "../SingleTon/SingletonBase.h"
#include <list>
#include <memory>

class Object3D;
class ShadowCamera;
class ShadowMap;
class FrustumCulling;

class Object3DManager : public SingletonBase<Object3DManager>
{
public:

	void Push(Object3D* _obj);
	void Pop(Object3D* _obj);

	// 削除せずに、管理リストから取り除く
	void Detach(Object3D* _obj);

	void DeleteAllObject2D();

	void SortByOrder();

	// 今のフレームのメインカメラの視錐台(Update の先頭で更新される)。インスタンシングのカリングで使う
	const FrustumCulling& GetFrustumCulling() const;

private:

	std::list<Object3D*>* objects;
	bool needSortDraw;
	Object3D* running;
	std::unique_ptr<FrustumCulling> frustumCulling;

	friend class SingletonBase<Object3DManager>;

	Object3DManager();
	~Object3DManager();

	void Update();
	void Draw();

	// シャドウマップ用の描画
	void DrawShadow(const ShadowCamera& _camera, const ShadowMap& _shadowMap);

	friend class Application;
	friend class PostEffectCreater;
	friend class ShadowMapCreater;
};