#ifndef WATER_SPLASH
#define WATER_SPLASH

// 水しぶきによる、水面の高さ h と傾き grad(x 方向, z 方向)、泡の量 foam(0〜1)。
// ・中心の盛り上がり(しぶき) : すぐ持ち上がって、早く沈む
// ・広がる波紋 : 輪が外へ進みながら、弱まっていく
void EvalSplashes(float2 p, float time,out float h, out float2 grad, out float foam)
{
    h = 0.0f;
    grad = float2(0.0f, 0.0f);
    foam = 0.0f;
    const float M_PI_2 = 6.2831853f;
    float kRing = M_PI_2 / splashRingLength;

    [unroll]
    for (int i = 0; i < 8; ++i)
    {
        float4 s = splashes[i];
        float age = time - s.z;
        
        if (s.w > 0.0f && age >= 0.0f && age <= splashLife)
        {
            float2 diff = p - s.xy;
            float r = length(diff);
            float2 dir = diff / max(r, 0.001f);
            
            float stregth = s.w;
            float fade = exp(-age * splashDecay) * stregth;
            
            float radius = age * splashSpeed;
            float w = 12.0f + age * 12.0f;
            float d = r - radius;
            float env = exp(-(d * d) / (w * w));
            float phase = d * kRing;
            
            float ringA = splashHeight * fade / (1.0f + r * 0.02f);
            float ringH = ringA * env * cos(phase);
            float dRing = ringA * env * (-2.0f * d / (w * w) * cos(phase) - kRing * sin(phase));
            
            float cr = splashCrownRadius;
            float crownT = saturate(age * 15.0f) * exp(-age * 4.5f);
            float g = exp(-(r * r) / (cr * cr));
            float crownH = splashCrown * stregth * crownT * g;
            float dCrown = crownH * (2.0f * r / (cr * cr));
            
            h += ringH + crownH;
            grad += dir * (dRing + dCrown);
            
            foam += stregth * (g * exp(-age * 2.5f) + env * exp(-age * 3.0f) * 0.5f);
        }
    }

    foam = saturate(foam * splashFoamScale);
}


#endif
