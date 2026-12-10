#pragma once
#include "../Shader/Shader.h"
#include "Object3DManager.h"
#include "../FrustumCulling/FrustumCulling.h"
#include "../Instancing/InstanceBatch.h"
#include <memory>

class Camera3D;
class ShadowCamera;
class ShadowMap;

class Object3D : public ShaderSupport
{
public:

    Object3D() { Object3DManager::GetInstance()->Push(this); isDestory = false; drawOrder = 0; transform = Transform(); };
    virtual ~Object3D() { Object3DManager::GetInstance()->Pop(this); };

    Transform& GetTransform() { return transform; }

    // Object3DManager の自動 Update / Draw から外す(他のクラスが部品として持つとき用)。
    // 外した後も、delete は持ち主がする
    void DetachFromManager() { Object3DManager::GetInstance()->Detach(this); }

    void DestoryMe() { isDestory = true; }

    bool IsDestory() { return isDestory; }

    void SetDrawOrder(int order)
    {
        drawOrder = order;
    }

    inline int GetDrawOrder() const { return drawOrder; }

    std::string GetTag() { return tag;; }
    void SetTag(std::string& _tag) { tag = _tag; }

    inline FrustumCulling::BoundingBox& GetLocalBoundingBox() { return boundingBox; }
    inline FrustumCulling::BoundingBox& GetWorldBoundingBox() { return worldBoundingBox; }

    virtual void CalculateBoundingBox() = 0;

    // ---- インスタンシング ----
    // InstanceBatch を渡すと、この Object3D 1つが、バッチに登録された全インスタンスを描画する。
    // (自分の transform は使われない。各インスタンスのワールド行列は InstanceBatch が持つ)
    // nullptr を渡すと、通常の描画に戻る。対応している形状だけが override する(今は FBXModel)
    // (対応していない形状は、この基底の実装が呼ばれて、何もせずに警告だけを出す)
    virtual void EnableInstancing(std::shared_ptr<InstanceBatch> _batch) { OutputDebugStringW(L"EnableInstancing: この形状はインスタンシングに未対応です\n"); }
    InstanceBatch* GetInstanceBatch() const { return instanceBatch.get(); }
    bool IsInstanced() const { return instanceBatch != nullptr; }


    virtual bool IsTransparent() const { return false; }


protected:
    Transform transform;

    virtual void Update() {};
    virtual void Draw() {};

    // シャドウマップ用の描画
    virtual void DrawShadow(const ShadowCamera& _shadowCamera, const ShadowMap& _shadowMap) {};

    virtual void VertexMapping(const Camera3D* _camera) { ; }

    virtual void ShaderParamSerializeImgui() {};

    friend class Object3DManager;

    std::string tag;

    FrustumCulling::BoundingBox boundingBox;
    FrustumCulling::BoundingBox worldBoundingBox;

    std::shared_ptr<InstanceBatch> instanceBatch;

private:
    bool isDestory;
    int drawOrder;
};