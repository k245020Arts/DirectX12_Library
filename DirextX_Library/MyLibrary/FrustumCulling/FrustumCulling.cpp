#include "FrustumCulling.h"

FrustumCulling::FrustumCulling()
{
}

FrustumCulling::~FrustumCulling()
{
}

void FrustumCulling::FrustumPlanes()
{
	Matrix vpMatrix = Camera3D::GetInstance()->GetViewMatrix() * Camera3D::GetInstance()->GetProjectionMatrix();

	vpMatrix.Transpose();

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

void FrustumCulling::FrustumCorners()
{
	const Vector3 corners[] = {
		Vector3(-1, -1, -1),
		Vector3(1, -1, -1),
		Vector3(1,  1, -1),
		Vector3(-1,  1, -1),
		Vector3(-1, -1,  1),
		Vector3(1, -1,  1),
		Vector3(1,  1,  1),
		Vector3(-1,  1,  1) };

	Matrix vpMatrix = Camera3D::GetInstance()->GetViewMatrix() * Camera3D::GetInstance()->GetProjectionMatrix();

	vpMatrix.Transpose();

	for (int i = 0; i != 8; i++)
	{
		Vector3 q = corners[i];
		vpMatrix.TransformPoint(q);
		frCorners[i] = q / 1.0f;
	}
}

bool FrustumCulling::isBoxInFrustum(const BoundingBox& b)
{
	for (int i = 0; i < 6; i++)
	{
		int r = 0;
		/*r += (frPlanes[i].Dot(Vector4(b.min.x, b.min.y, b.min.z, 1.f)) < 0) ? 1 : 0;
		r += (frPlanes[i].Dot(Vector4(b.max.x, b.min.y, b.min.z, 1.f)) < 0) ? 1 : 0;
		r += (frPlanes[i].Dot(Vector4(b.min.x, b.max.y, b.min.z, 1.f)) < 0) ? 1 : 0;
		r += (frPlanes[i].Dot(Vector4(b.max.x, b.max.y, b.min.z, 1.f)) < 0) ? 1 : 0;
		r += (frPlanes[i].Dot(Vector4(b.min.x, b.min.y, b.max.z, 1.f)) < 0) ? 1 : 0;
		r += (frPlanes[i].Dot(Vector4(b.max.x, b.min.y, b.max.z, 1.f)) < 0) ? 1 : 0;
		r += (frPlanes[i].Dot(Vector4(b.min.x, b.max.y, b.max.z, 1.f)) < 0) ? 1 : 0;
		r += (frPlanes[i].Dot(Vector4(b.max.x, b.max.y, b.max.z, 1.f)) < 0) ? 1 : 0;*/
		r += FrustumPlanesDot(frPlanes[i], b.min.x, b.min.y, b.min.z);
		r += FrustumPlanesDot(frPlanes[i], b.max.x, b.min.y, b.min.z);
		r += FrustumPlanesDot(frPlanes[i], b.min.x, b.max.y, b.min.z);
		r += FrustumPlanesDot(frPlanes[i], b.max.x, b.max.y, b.min.z);
		r += FrustumPlanesDot(frPlanes[i], b.min.x, b.min.y, b.max.z);
		r += FrustumPlanesDot(frPlanes[i], b.max.x, b.min.y, b.max.z);
		r += FrustumPlanesDot(frPlanes[i], b.min.x, b.max.y, b.max.z);
		r += FrustumPlanesDot(frPlanes[i], b.max.x, b.max.y, b.max.z);
		if (r == 8) 
			return false;
	}


	float x[8], y[8], z[8];

	for (int i = 0; i < 8; i++) {
		x[i] = frCorners[i].x;
		y[i] = frCorners[i].y;
		z[i] = frCorners[i].z;
	}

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

bool FrustumCulling::FrusturmCornersCross(const Vector3* corners,float value,int axis,bool greater)
{
	int r = 0;

	for (int i = 0; i < 8; i++) {
		float v = (axis == 0) ? corners[i].x :(axis == 1) ?  corners[i].y : corners[i].z;

		r += (greater ? (v > value) : (v < value)) ? 1 : 0;
	}

	return r != 8;
}

int FrustumCulling::FrustumPlanesDot(const Vector4 frPlanes,float _a, float _b, float _c)
{
	return (frPlanes.Dot(Vector4(_a, _b, _c, 1.f)) < 0) ? 1 : 0;
}
