#pragma once

#include "KitPrefab/EffectObject.h"

namespace onitaiji {

inline toy::kit::EffectObjectDesc WaterEffect()
{
    return {
        .particles = toy::kit::EffectObjectDesc::Particles{
            .texture = "Field/parts.jpg",
            .desc = {
                .mode = toy::ParticleMode::Water,
                .maxParticles = 60,
                .particleLife = 1.5f,
                .size = 2.0f,
                .spawnRatePerSec = 5.0f,
                .spawnRampSec = 1.6f,
                .spread = 1.0f,
                .gravity = 6.0f,
                .emitterOffset = Vector3(0.0f, -1.0f, 0.0f),
            },
        },
        .pointLight = toy::kit::EffectObjectDesc::PointLight{.color = Vector3(0.5f, 0.5f, 1.0f)},
        .scale = 0.2f,
    };
}

} // namespace onitaiji
