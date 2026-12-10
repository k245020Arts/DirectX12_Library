cbuffer BillboardCamera : register(b9)
{
    float4 billboardCameraPosition;
    float4 billboardCameraUp;
};

float3 GetBillboardPosition(float3 localPosition, float4x4 worldMatrix)
{
    float3 centerPosition = mul(worldMatrix, float4(0.0f, 0.0f, 0.0f, 1.0f)).xyz;

    // Assumes the instance world matrix contains scale/translation.
    float3 scale;
    scale.x = length(mul(worldMatrix, float4(1.0f, 0.0f, 0.0f, 0.0f)).xyz);
    scale.y = length(mul(worldMatrix, float4(0.0f, 1.0f, 0.0f, 0.0f)).xyz);

    float3 toCamera = billboardCameraPosition.xyz - centerPosition;

#if defined(BILLBOARD_Y)

    // Y-axis billboard: horizontal rotation only.
    const float3 worldUp = float3(0.0f, 1.0f, 0.0f);
    float3 forward = float3(toCamera.x, 0.0f, toCamera.z);

    if (dot(forward, forward) < 0.000001f)
        forward = float3(0.0f, 0.0f, -1.0f);

    forward = normalize(forward);
    float3 right = normalize(cross(worldUp, forward));
    float3 up = worldUp;

    return centerPosition + right * localPosition.x * scale.x + up * localPosition.y * scale.y;

#elif defined(BILLBOARD_ALL)

    // Full billboard: orient toward the camera in all directions.
    float3 forward = toCamera;

    if (dot(forward, forward) < 0.000001f)
        forward = float3(0.0f, 0.0f, -1.0f);

    forward = normalize(forward);
    float3 cameraUp = normalize(billboardCameraUp.xyz);
    float3 right = cross(cameraUp, forward);

    // Handle cameraUp parallel to forward.
    if (dot(right, right) < 0.000001f)
    {
        right = cross(float3(0.0f, 1.0f, 0.0f), forward);
        if (dot(right, right) < 0.000001f)
            right = cross(float3(1.0f, 0.0f, 0.0f), forward);
    }

    right = normalize(right);
    float3 up = normalize(cross(forward, right));

    return centerPosition + right * localPosition.x * scale.x + up * localPosition.y * scale.y;

#else

    return mul(worldMatrix, float4(localPosition, 1.0f)).xyz;

#endif
}

