#ifndef PARTICLE_COMMON
#define PARTICLE_COMMON

cbuffer Transform : register(b0)
{
    float4x4 World;
    float4x4 View;
    float4x4 Proj;
};

// ParticleRenderer::CameraParam ‚Æ“¯‚¶•À‚Ñ
cbuffer ParticleCamera : register(b9)
{
    float4 cameraPosition;
    float4 cameraUp;
    float bloomIntensity;
    float yAxisOnly;
    float2 particlePad;
};

struct ParticleVSOutput
{
    float4 svpos : SV_POSITION;
    float4 color : COLOR;
    float2 uv : TEXCOORD;
};

#endif
