#include "../Helper/ShaderHelper.hlsli"

cbuffer GrassStruct : register(b8)
{
    float grassTime;
    
    float hitTime;
    float hitRadius;
    float hitStrength;

    float4 playerPosition;
};

VSOutput main(ModelVSInput input, uint instNo : SV_InstanceID)
{
    VSOutput output = (VSOutput) 0;

    float4 localPos = float4(input.pos, 1.0f);
    // インスタンシングのときは、インスタンスごとのワールド行列と影フラグ(そうでなければ、b0 の World と SV_InstanceID)
    float4x4 W = ResolveWorld(input);
    uint shadowNo = ResolveShadowNo(input, instNo);

    float4 worldPos = mul(W, localPos);
    
    float height = saturate(input.pos.y);
    float windSpeed = grassTime * 4.0f;
    float offset = sin(windSpeed + worldPos.x) * 15.0f;
    
    worldPos.x += offset * height;
    worldPos.z += offset * height;
    
    // 草とプレイヤーのXZ平面上の距離
    float2 grassXZ = worldPos.xz;
    float2 playerXZ = playerPosition.xz;

    float2 direction = grassXZ - playerXZ;
    float distanceToPlayer = length(direction);

    // プレイヤーから離れる方向
    direction = normalize(direction + 0.0001f);

    // 接触影響範囲
    float influence = 1.0f - smoothstep(0.0f,hitRadius,distanceToPlayer);

    // 接触してからの経過時間
    float elapsed = grassTime - hitTime;

    // 接触後、時間経過で揺れを減衰させる
    float decay = exp(-elapsed * 3.5f);

    // 少し揺れ戻るようにする
    float bounce = 1.0f + sin(elapsed * 18.0f) * 0.25f;

    // 接触による変形量
    float push = hitStrength * influence * decay * bounce * height;

    // 草をプレイヤーから離れる方向に倒す
    worldPos.x += direction.x * push;
    worldPos.z += direction.y * push;
    
    float4 shadowPos = worldPos;
    if (shadowNo == 1)
    {
        shadowPos = mul(shadow, worldPos);
    }
    float4 viewPos = mul(View, shadowPos); //影を出す設定をしてなかったらワールド座標
    float4 projPos = mul(Proj, viewPos);

    float4 normal = float4(input.normal.xyz, 0.0);
    
    
    output.color = input.color;
    output.uv = input.uv; // ここが変更点。入力からuvを渡す
    output.normal = mul(W, normal);
    output.instNo = shadowNo;
    output.shadowPosition = mul(lightViewProjection, worldPos);
    output.worldPosition = worldPos;
    
    output.svpos = projPos;
    
    return output;
}