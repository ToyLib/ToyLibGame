#pragma once

#include "Render/RenderItemPayloads.h"
#include <cstdint>

namespace toy {

//--------------------------------------------------------------
// PushConstants
//  描画ごとに渡す定数。メンバーの順序とサイズは対応するシェーダーの配置に揃える。
//--------------------------------------------------------------
struct VKSpritePC
{
    float world[16];
    float colorAlpha[4];
    float uvRect[4];      // xy = offset, zw = scale
};

struct VKOceanPC
{
    // 水平な正方形なので平行移動と一辺だけで変換できる。
    float centerSize[4];
    OceanPayload surface;
};
static_assert(sizeof(VKOceanPC) == 128);

struct VKMeshPC
{
    float world[16];
    float baseColor_useTex[4];  // w = useTex
    float misc[4];              // x=specPower y=toon z=overrideEnabled w=alpha
    float overrideColor[4];
};

struct VKShadowPC
{
    float world[16];
};

struct VKUnlitQuadPC
{
    float world[16];
    float tintAlpha[4]; // xyz=tint, w=alpha
    std::int32_t fogMode;
    std::int32_t alphaMask;
};

struct VKDebugPC
{
    float world[16];
    float color[4];
    float params[4]; // x=useLight
};

struct VKSkyPC
{
    float world[16];
};

struct VKFadePC
{
    float colorAlpha[4];
};

struct VKSurfacePC
{
    float world[16];
    float tintOpacity[4];
    float params0[4]; // x=flipX, y=flipY, z=mode, w=scanlineStrength
    float params1[4]; // x=time, y=distortStrength, z=fresnel, w=fresnelPow
    float params2[4]; // x=waveSpeed, y=swayStrength, z=sparkleStrength, w=isRT
};

struct VKPostEffectPC
{
    float params0[4]; // x=postType, y=intensity, z=time, w=flipY
};

struct VKParticlePC
{
    float cameraRight[4];
    float cameraUp[4];
    float params[4]; // x=size, y=lifeMax
};

struct VKParticleUpdatePC
{
    float deltaTime;
    float time;
    float lifeMax;
    int   mode;

    float emitterPos[4];
    float misc0[4];      // x=gravity, y=lift, z=spread, w=spawnRate
    float misc1[4];      // x=spawnRampSec, y=maxParticles, z=respawnTop, w=reserved

    float fieldCenter[4]; // xyz=field center
    float fieldExtent[4]; // xyz=field extent
    float wind[4];        // xyz=wind
};
static_assert(sizeof(VKParticleUpdatePC) == 112, "VKParticleUpdatePC must be 112 bytes");

} // namespcae toy
