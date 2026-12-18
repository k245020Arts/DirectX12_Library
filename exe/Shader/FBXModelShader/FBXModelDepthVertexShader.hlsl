struct DepthVSInput
{
    float3 pos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
    float3 tangent : TANGENT;
    float4 color : COLOR;
    uint4 boneno : BONENO;
    float4 weights : WEIGHT;
#ifdef INSTANCED
    // インスタンシング用(BasicShaderHeader.hlsli の ModelVSInput と同じ)
    float4 instWorld0 : INSTANCEWORLD0;
    float4 instWorld1 : INSTANCEWORLD1;
    float4 instWorld2 : INSTANCEWORLD2;
    float4 instWorld3 : INSTANCEWORLD3;
    float4 instParam : INSTANCEPARAM;
#endif
};

cbuffer Transform : register(b0)
{
    float4x4 World;
    float4x4 View;
    float4x4 Proj;
    float4 uvRect;
};

#define BONE_MAX 1024
cbuffer BoneBuffer : register(b2)
{
    matrix bones[BONE_MAX];
};

float4 DepthVS_FBX(DepthVSInput input) : SV_POSITION
{
    float4 localPos = float4(input.pos, 1.0f);

    float4 bonePos =
        mul(bones[input.boneno[0]], localPos) * input.weights[0] +
        mul(bones[input.boneno[1]], localPos) * input.weights[1] +
        mul(bones[input.boneno[2]], localPos) * input.weights[2] +
        mul(bones[input.boneno[3]], localPos) * input.weights[3];

    float weightSum = input.weights[0] + input.weights[1] +
        input.weights[2] + input.weights[3];
    if (weightSum < 0.001f)
    {
        bonePos = localPos;
    }

#ifdef INSTANCED
    float4x4 W = transpose(float4x4(input.instWorld0, input.instWorld1, input.instWorld2, input.instWorld3));
#else
    float4x4 W = World;
#endif

    float4 worldPos = mul(W, bonePos);
    float4 lightViewPos = mul(View, worldPos);
    return mul(Proj, lightViewPos);
}
