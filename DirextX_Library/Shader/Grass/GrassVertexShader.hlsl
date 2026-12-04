#include "../Helper/ShaderHelper.hlsli"

cbuffer GrassStruct : register(b8)
{
    float grassTime;
    
    float hitTime;
    float hitRadius;
    float hitStrength;

    float4 playerPosition;
    float4 playerMoveDirection;
    
    float4 grassWindDirection;
    
    float grassSpeed = 4.0f;
    float grassStrength = 15.0f;
};

VSOutput main(ModelVSInput input, uint instNo : SV_InstanceID)
{
    VSOutput output = (VSOutput) 0;

    float4 localPos = float4(input.pos, 1.0f);
    float4 worldPos = mul(World, localPos);
    
    // 頂点の高さ
    // 草の根元が0、先端が1になるモデルを想定
    float height = saturate(input.pos.y);

    // ----------------------------------
    // 風による揺れ
    // ----------------------------------

    // 風向きをXZ平面に変換して正規化
    float2 windDir = grassWindDirection.xz;
    float windLength = length(windDir);

    if (windLength > 0.001f)
    {
        windDir /= windLength;
    }
    else
    {
        windDir = float2(1.0f, 0.0f);
    }

    // 既存の風パラメーターを維持
    float windSpeed = grassTime * grassSpeed;
    float offset = sin(windSpeed + worldPos.x) * grassStrength;

    // 風向きに応じて草を揺らす
    worldPos.x += windDir.x * offset * height;
    worldPos.z += windDir.y * offset * height;

    // XZ平面でのプレイヤーとの距離
    float2 toGrass = worldPos.xz - playerPosition.xz;
    float distanceToPlayer = length(toGrass);

    // プレイヤーの近くほど影響を強くする
    float influence = 1.0f - smoothstep(0.0f, hitRadius, distanceToPlayer);

    // プレイヤーの移動方向
    float2 moveDir = normalize(playerMoveDirection.xz);

    // 接触してからの経過時間
    float elapsed = max(grassTime - hitTime, 0.0f);

    // 時間経過による復元
    float recovery = exp(-elapsed * 3.0f);

    // 草の倒れ具合
    float bend = hitStrength *influence *recovery *height;

    // 移動方向に草を倒す
    worldPos.x += moveDir.x * bend;
    worldPos.z += moveDir.y * bend;
    
    float4 shadowPos = worldPos;
    if (instNo == 1)
    {
        shadowPos = mul(shadow, worldPos);
    }
    float4 viewPos = mul(View, shadowPos); //影を出す設定をしてなかったらワールド座標
    float4 projPos = mul(Proj, viewPos);

    float4 normal = float4(input.normal.xyz, 0.0);
    
    
    output.color = input.color;
    output.uv = input.uv; // ここが変更点。入力からuvを渡す
    output.normal = mul(World, normal);
    output.instNo = instNo;
    output.shadowPosition = mul(lightViewProjection, worldPos);
    output.worldPosition = worldPos;
    
    output.svpos = projPos;
    
    return output;
}