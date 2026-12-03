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

    void FrustumPlanes();
    void FrustumCorners();

    bool isBoxInFrustum(const BoundingBox& b);

   

private:

    int FrustumPlanesDot(const Vector4 frPlanes,float _a,float _b,float _c);
    bool FrusturmCornersCross(const Vector3* corners, float value, int axis, bool greater);

    Vector4 frPlanes[6];
    Vector3 frCorners[8];
};

