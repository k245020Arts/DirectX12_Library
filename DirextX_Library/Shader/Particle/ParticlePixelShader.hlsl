#include "ParticleCommon.hlsli"

Texture2D<float4> particleTexture : register(t0);
SamplerState particleSampler : register(s0);

struct ParticlePSOutput
{
    float4 color : SV_TARGET0;
    float4 bloom : SV_TARGET1;
};

float4 SampleParticle(ParticleVSOutput input)
{
    float4 color = particleTexture.Sample(particleSampler, input.uv) * input.color;
    clip(color.a - 0.001f);
    return color;
}

ParticlePSOutput ParticlePsMain(ParticleVSOutput input)
{
    float4 color = SampleParticle(input);

    ParticlePSOutput output;
    output.color = color;
    output.bloom = float4(color.rgb * bloomIntensity, color.a);
    return output;
}

// Multiply blend ignores alpha, so fade toward white (= no change).
ParticlePSOutput ParticlePsMultiply(ParticleVSOutput input)
{
    float4 color = SampleParticle(input);

    ParticlePSOutput output;
    output.color = float4(lerp(float3(1.0f, 1.0f, 1.0f), color.rgb, saturate(color.a)), 1.0f);
    output.bloom = float4(0.0f, 0.0f, 0.0f, 0.0f);
    return output;
}
