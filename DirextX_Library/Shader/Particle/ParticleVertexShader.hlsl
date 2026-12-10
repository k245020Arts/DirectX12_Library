#include "ParticleCommon.hlsli"

struct ParticleVSInput
{
    float3 pos : POSITION;
    float2 uv : TEXCOORD;
    float4 positionRotation : IPOSITION;
    float2 size : ISIZE;
    float4 color : ICOLOR;
    float4 uvRect : IUVRECT;
};

ParticleVSOutput ParticleVsMain(ParticleVSInput input)
{
    float3 center = input.positionRotation.xyz;
    float3 forward = cameraPosition.xyz - center;
    float3 upHint = cameraUp.xyz;

    if (yAxisOnly > 0.5f)
    {
        forward.y = 0.0f;
        upHint = float3(0.0f, 1.0f, 0.0f);
    }
    if (dot(forward, forward) < 0.000001f)
        forward = float3(0.0f, 0.0f, -1.0f);
    forward = normalize(forward);

    float3 right = cross(upHint, forward);
    if (dot(right, right) < 0.000001f)
        right = cross(float3(1.0f, 0.0f, 0.0f), forward);
    right = normalize(right);
    float3 up = yAxisOnly > 0.5f ? upHint : normalize(cross(forward, right));

    // Use only the sign of the billboard quad, so the size does not depend on the texture size.
    float2 corner = sign(input.pos.xy) * 0.5f * input.size;

    // "right" points to screen-left (same as BillboardCommon), so this is counter-clockwise on screen.
    float s, c;
    sincos(input.positionRotation.w, s, c);
    float2 rotated = float2(c * corner.x + s * corner.y, -s * corner.x + c * corner.y);

    float3 worldPosition = center + right * rotated.x + up * rotated.y;

    ParticleVSOutput output;
    output.svpos = mul(Proj, mul(View, float4(worldPosition, 1.0f)));
    output.color = input.color;
    output.uv = input.uvRect.xy + input.uv * input.uvRect.zw;
    return output;
}
