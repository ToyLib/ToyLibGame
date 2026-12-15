#pragma once

#include "Project.h"
#include "Studio/PreviewGuides.h"
#include "Engine/Developer/SensorGuide.h"
#include "Physics/BoundingVolumeComponent.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>

namespace character_designer {

inline constexpr ImU32 BodyColor = IM_COL32(87, 226, 255, 255);
inline constexpr ImU32 AttackColor = IM_COL32(255, 112, 86, 255);
inline constexpr ImU32 VisionColor = IM_COL32(114, 242, 153, 255);
inline constexpr ImU32 NearColor = IM_COL32(255, 208, 93, 255);

// プレビューのActorは原点・回転なし。Yawはメッシュの向きだけを補正する。
// 本体と攻撃はそれぞれ同じ素のメッシュ境界から計算する。
inline toy::Cube ColliderBounds(const toy::Cube& mesh, float scale, const Collider& collider)
{
    using Bounds = toy::BoundingVolumeComponent;
    auto box = Bounds::AdjustedBounds(mesh, Vector3::Zero, Vector3(scale, scale, scale));
    const auto& o = collider.offset;
    const auto& s = collider.scale;
    // Character と同じく、Offset はモデルの Scale に追従させる。
    return Bounds::AdjustedBounds(box, Vector3(o[0], o[1], o[2]) * scale, Vector3(s[0], s[1], s[2]));
}

inline float NearRadius(const CharacterData& c)
{
    return std::min(c.sight, c.nearDistance);
}

struct Guides : studio::PreviewGuides
{
    void Range(float radius) const
    {
        Vector3 previous(0, 0, radius);
        for (int i = 1; i <= 64; ++i)
        {
            const float angle = Math::TwoPi * i / 64.f;
            const Vector3 next(std::sin(angle) * radius, 0, std::cos(angle) * radius);
            Line(previous, next, IM_COL32(255, 140, 90, 165));
            previous = next;
        }
    }

    void Sensor(const CharacterData& c, bool top) const
    {
        toy::DrawSensorGuide(Math::ToRadians(c.fov), c.sight, NearRadius(c), top,
            [&](const Vector3& a, const Vector3& b, bool nearRange)
            {
                Line(a, b, nearRange ? NearColor : VisionColor);
            });
    }
};

} // namespace character_designer
