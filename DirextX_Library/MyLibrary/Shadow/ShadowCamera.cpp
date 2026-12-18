#include "ShadowCamera.h"
#include <algorithm>
#include <cmath>

void ShadowCamera::Update()
{

    Vector3 direction = lightDirection.Normalize();
    if (direction.SquareSize() < 0.000001f)
    {
        direction = Vector3(0.0f, -1.0f, 0.0f);
    }

    Vector3 cameraUp = up;
    if (std::fabs(direction.Dot(cameraUp)) > 0.99f)
    {
        cameraUp = Vector3(0.0f, 0.0f, 1.0f);
    }

    // ---- テクセルスナップ: targetをライト空間のテクセル幅の倍数に丸める ----
    Vector3 snappedTarget = target;
    if (texelSnap && mapWidth > 0 && mapHeight > 0)
    {
        const DirectX::XMVECTOR f = DirectX::XMVectorSet(direction.x, direction.y, direction.z, 0.0f);
        const DirectX::XMVECTOR u = DirectX::XMVectorSet(cameraUp.x, cameraUp.y, cameraUp.z, 0.0f);
        const DirectX::XMVECTOR r = DirectX::XMVector3Normalize(DirectX::XMVector3Cross(u, f)); // LookAtLHのx軸
        const DirectX::XMVECTOR v = DirectX::XMVector3Cross(f, r);                     // y軸
        const DirectX::XMVECTOR t = DirectX::XMVectorSet(target.x, target.y, target.z, 0.0f);

        const float texelX = orthographicWidth / static_cast<float>(mapWidth);
        const float texelY = orthographicHeight / static_cast<float>(mapHeight);

        float x = DirectX::XMVectorGetX(DirectX::XMVector3Dot(t, r));
        float y = DirectX::XMVectorGetX(DirectX::XMVector3Dot(t, v));
        const float z = DirectX::XMVectorGetX(DirectX::XMVector3Dot(t, f));

        x = std::floor(x / texelX) * texelX;
        y = std::floor(y / texelY) * texelY;

        DirectX::XMVECTOR s = DirectX::XMVectorScale(r, x);
        s = DirectX::XMVectorAdd(s, DirectX::XMVectorScale(v, y));
        s = DirectX::XMVectorAdd(s, DirectX::XMVectorScale(f, z));
        snappedTarget = Vector3(DirectX::XMVectorGetX(s), DirectX::XMVectorGetY(s), DirectX::XMVectorGetZ(s));
    }

    position = snappedTarget - direction * distance;

    const auto eye = DirectX::XMVectorSet(position.x, position.y, position.z, 1.0f);
    const auto lookAt = DirectX::XMVectorSet(snappedTarget.x, snappedTarget.y, snappedTarget.z, 1.0f);
    const auto upVector = DirectX::XMVectorSet(cameraUp.x, cameraUp.y, cameraUp.z, 0.0f);

    viewMatrix = DirectX::XMMatrixLookAtLH(eye, lookAt, upVector);
    projectionMatrix = DirectX::XMMatrixOrthographicLH(orthographicWidth, orthographicHeight, nearZ, farZ);
}

void ShadowCamera::SetDistance(float value)
{
    distance = (std::max)(value, nearZ + 0.01f);
}

void ShadowCamera::SetOrthographicSize(float width, float height)
{
    orthographicWidth = (std::max)(width, 0.01f);
    orthographicHeight = (std::max)(height, 0.01f);
}

void ShadowCamera::SetNearFar(float nearValue, float farValue)
{
    nearZ = (std::max)(nearValue, 0.01f);
    farZ = (std::max)(farValue, nearZ + 0.01f);

    if (distance <= nearZ)
    {
        distance = nearZ + 0.01f;
    }
}

void ShadowCamera::SetDirection(const Vector3& _direction)
{
    lightDirection = _direction;
}
