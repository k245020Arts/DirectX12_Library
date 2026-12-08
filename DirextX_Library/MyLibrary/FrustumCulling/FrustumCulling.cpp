#include "FrustumCulling.h"

FrustumCulling::FrustumCulling()
{
}

FrustumCulling::~FrustumCulling()
{
}

void FrustumCulling::FrustumPlanes()
{
	BuildPlanes(DirectX::XMMatrixMultiply(Camera3D::GetInstance()->GetViewMatrix(), Camera3D::GetInstance()->GetProjectionMatrix()));
}

void FrustumCulling::FrustumCorners()
{
	BuildCorners(DirectX::XMMatrixMultiply(Camera3D::GetInstance()->GetViewMatrix(), Camera3D::GetInstance()->GetProjectionMatrix()));
}

void FrustumCulling::SetFromViewProjection(const DirectX::XMMATRIX& _view, const DirectX::XMMATRIX& _proj)
{
	const DirectX::XMMATRIX vp = DirectX::XMMatrixMultiply(_view, _proj);
	BuildPlanes(vp);
	BuildCorners(vp);
}

void FrustumCulling::BuildPlanes(const DirectX::XMMATRIX& _viewProjection)
{
	// 行ベクトル規約(v * VP)なので、VP を転置した「行」が、VP の「列」になる
	const DirectX::XMMATRIX vpMatrix = DirectX::XMMatrixTranspose(_viewProjection);

	Vector4 vRight;
	DirectX::XMStoreFloat4(&vRight, vpMatrix.r[0]);
	Vector4 vUp;
	DirectX::XMStoreFloat4(&vUp, vpMatrix.r[1]);
	Vector4 vForward;
	DirectX::XMStoreFloat4(&vForward, vpMatrix.r[2]);
	Vector4 vPos;
	DirectX::XMStoreFloat4(&vPos, vpMatrix.r[3]);

	frPlanes[0] = vPos + vRight;
	frPlanes[1] = vPos - vRight;
	frPlanes[2] = vPos + vUp;
	frPlanes[3] = vPos - vUp;
	frPlanes[4] = vForward;
	frPlanes[5] = vPos - vForward;
}

void FrustumCulling::BuildCorners(const DirectX::XMMATRIX& _viewProjection)
{
	DirectX::XMVECTOR determinant;
	const DirectX::XMMATRIX invVP = DirectX::XMMatrixInverse(&determinant, _viewProjection);

	const Vector3 ndcCorners[8] =
	{
		{-1, -1, 0},
		{ 1, -1, 0},
		{ 1,  1, 0},
		{-1,  1, 0},

		{-1, -1, 1},
		{ 1, -1, 1},
		{ 1,  1, 1},
		{-1,  1, 1}
	};

	for (int i = 0; i < 8; i++)
	{
		DirectX::XMVECTOR p = DirectX::XMLoadFloat3(&ndcCorners[i]);

		p = DirectX::XMVector3TransformCoord(p, invVP);

		DirectX::XMStoreFloat3(&frCorners[i], p);
	}
}

bool FrustumCulling::isBoxInFrustum(const BoundingBox& b) const
{
	// 平面ごとに「その平面の法線の向きに一番飛び出している頂点」だけを調べる。
	// その頂点が外側(< 0)なら、8頂点すべてが外側なので、箱ごと外側にある。
	// (8頂点すべてを調べて「全部が外側か」を数えるのと、結果は同じ)
	for (int i = 0; i < 6; i++)
	{
		const Vector4& p = frPlanes[i];

		const float x = (p.x >= 0.0f) ? b.max.x : b.min.x;
		const float y = (p.y >= 0.0f) ? b.max.y : b.min.y;
		const float z = (p.z >= 0.0f) ? b.max.z : b.min.z;

		if (p.x * x + p.y * y + p.z * z + p.w < 0.0f)
		{
			return false;
		}
	}

	// 大きな箱が、視錐台のすぐ外の角をかすめるときの見逃し対策
	// (視錐台のコーナーが、すべて箱の片側にあるなら、交差しない)
	if (!FrusturmCornersCross(frCorners, b.max.x, 0, true))
		return false;
	if (!FrusturmCornersCross(frCorners, b.min.x, 0, false))
		return false;

	if (!FrusturmCornersCross(frCorners, b.max.y, 1, true))
		return false;
	if (!FrusturmCornersCross(frCorners, b.min.y, 1, false))
		return false;

	if (!FrusturmCornersCross(frCorners, b.max.z, 2, true))
		return false;
	if (!FrusturmCornersCross(frCorners, b.min.z, 2, false))
		return false;

	return true;
}

bool FrustumCulling::FrusturmCornersCross(const Vector3* corners, float value, int axis, bool greater) const
{
	int r = 0;

	for (int i = 0; i < 8; i++) {
		float v = (axis == 0) ? corners[i].x : (axis == 1) ? corners[i].y : corners[i].z;

		r += (greater ? (v > value) : (v < value)) ? 1 : 0;
	}

	return r != 8;
}
