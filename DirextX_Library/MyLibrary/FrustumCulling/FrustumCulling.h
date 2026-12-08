#pragma once
#include "../Helper/Helper.h"
#include "../Camera3D/Camera3D.h"

class FrustumCulling
{
public:

    struct BoundingBox
    {
        Vector4 min;
        Vector4 max;

        BoundingBox()
        {
            min.x = min.y = min.z = FLT_MAX;
            min.w = max.w = 1;
            max.x = max.y = max.z = -FLT_MAX;
        }
    };
    FrustumCulling();
    ~FrustumCulling();

    // メインカメラ(Camera3D)から作る(今までどおり)
    void FrustumPlanes();
    void FrustumCorners();

    // 任意のカメラから作る(影のライトカメラなど)。平面とコーナーの両方を作り直す
    void SetFromViewProjection(const DirectX::XMMATRIX& _view, const DirectX::XMMATRIX& _proj);

    bool isBoxInFrustum(const BoundingBox& b) const;

private:

    void BuildPlanes(const DirectX::XMMATRIX& _viewProjection);
    void BuildCorners(const DirectX::XMMATRIX& _viewProjection);
    bool FrusturmCornersCross(const Vector3* corners, float value, int axis, bool greater) const;

    Vector4 frPlanes[6];
    Vector3 frCorners[8];
};
