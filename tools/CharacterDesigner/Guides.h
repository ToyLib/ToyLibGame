#pragma once

#include "Project.h"
#include "Physics/BoundingVolumeComponent.h"
#include "Physics/SensorComponent.h"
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
    return Bounds::AdjustedBounds(box, Vector3(o[0], o[1], o[2]), Vector3(s[0], s[1], s[2]));
}

inline float NearRadius(float sight)
{
    return std::min(sight, toy::SensorComponent::Desc{}.nearOverrideDist);
}

struct Guides
{
    Matrix4 view;
    Matrix4 projection;
    ImVec2 size;
    ImDrawList* draw;

    void Line(Vector3 a, Vector3 b, ImU32 color) const
    {
        // 視野の端がカメラの後ろまで伸びても、手前の部分は残す。
        a = Vector3::TransformWithPerspDiv(a, view, 1);
        b = Vector3::TransformWithPerspDiv(b, view, 1);
        const float nearZ = -projection.mat[3][2] / projection.mat[2][2];
        if (a.z < nearZ && b.z < nearZ) return;
        if (a.z < nearZ) a += (b - a) * ((nearZ - a.z) / (b.z - a.z));
        if (b.z < nearZ) b += (a - b) * ((nearZ - b.z) / (a.z - b.z));
        auto screen = [&](Vector3 point)
        {
            const auto p = Vector3::TransformWithPerspDiv(point, projection, 1);
            return ImVec2((1 + p.x) * size.x * .5f, (1 - p.y) * size.y * .5f);
        };
        draw->AddLine(screen(a), screen(b), color, 1.8f);
    }

    void Grid(float range) const
    {
        const int extent = int(std::ceil(range));
        for (int i = -extent; i <= extent; ++i)
        {
            const auto color = IM_COL32(186, 210, 227, i % 5 ? 32 : 75);
            Line(Vector3(i, 0, -extent), Vector3(i, 0, extent), color);
            Line(Vector3(-extent, 0, i), Vector3(extent, 0, i), color);
        }
    }

    void Axes() const
    {
        Line(Vector3::Zero, Vector3::UnitX, IM_COL32(255, 87, 77, 255));
        Line(Vector3::Zero, Vector3::UnitY, IM_COL32(100, 240, 119, 255));
        Line(Vector3::Zero, Vector3::UnitZ, IM_COL32(73, 147, 255, 255));
    }

    void Box(const toy::Cube& box, ImU32 color) const
    {
        auto corner = [&](int i)
        {
            return Vector3(i & 1 ? box.max.x : box.min.x, i & 2 ? box.max.y : box.min.y,
                           i & 4 ? box.max.z : box.min.z);
        };
        for (int i = 0; i < 8; ++i)
            for (int axis : {1, 2, 4})
                if (!(i & axis)) Line(corner(i), corner(i | axis), color);
    }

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

    void Sensor(float fov, float sight, bool top) const
    {
        const float half = Math::ToRadians(fov * .5f);
        const float radius = NearRadius(sight);
        auto point = [](float angle, float distance, bool vertical)
        {
            const float t = std::sin(angle) * distance;
            return Vector3(vertical ? 0 : t, vertical ? t : 0, std::cos(angle) * distance);
        };
        // PhysWorld は距離と3次元の内積で判定する。水平・垂直断面で示す。
        for (bool vertical : {false, true})
        {
            if (top && vertical) continue;
            for (float edge : {-half, half})
                Line(point(edge, radius, vertical), point(edge, sight, vertical), VisionColor);
            for (int i = 0; i < 64; ++i)
            {
                const float a = i / 32.f - 1.f;
                const float b = (i + 1) / 32.f - 1.f;
                Line(point(a * half, sight, vertical), point(b * half, sight, vertical), VisionColor);
                Line(point(a * Math::Pi, radius, vertical), point(b * Math::Pi, radius, vertical), NearColor);
            }
        }
        Line(Vector3::Zero, Vector3(0, 0, sight), VisionColor);
    }
};

} // namespace character_designer
