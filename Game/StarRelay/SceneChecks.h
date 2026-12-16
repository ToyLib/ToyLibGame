#pragma once

#include "KitCore/SceneDiagnostics.h"

namespace game_entry::StarRelay {

inline constexpr char MenuFont[] = "ToyKit/Font/rounded-mplus-1c-bold.ttf";
inline constexpr char PulseSound[] = "ToyKit/SE/FireCast.wav";
inline constexpr char HitSound[] = "ToyKit/SE/Hit.wav";
inline constexpr char CollectSound[] = "ToyKit/SE/Cast.wav";

inline void CheckRunLayout(const toy::kit::SceneDesc& scene, const std::optional<toy::kit::PlayArea>& terrain,
                           toy::kit::SceneDiagnostics& report)
{
    const auto& file = report.layoutFile;
    const auto& area = scene.playArea ? scene.playArea : terrain;
    auto checkPosition = [&](const std::string& id, const Vector3& p) {
        if (area && (p.x < area->min.x || p.x > area->max.x || p.z < area->min.z || p.z > area->max.z))
            report.Report(file, id, "outside play area");
    };
    if (scene.player) checkPosition("player", scene.player->position);
    bool master = false, stars = false;
    for (const auto& npc : scene.npcs)
    {
        if (npc.type != "Master") continue;
        master = true;
        checkPosition(npc.type, npc.position);
    }
    if (!master) report.Report(file, "Master", "missing delivery NPC");
    for (const auto& marker : scene.markers)
    {
        if (marker.group == "Stars")
        {
            stars = true;
            checkPosition(marker.id, marker.position);
        }
        if (marker.group != "Spikes") continue;
        checkPosition(marker.id, marker.position);
        const auto* end = marker.route ? scene.FindMarker(marker.route->to) : nullptr;
        if (!end) report.Report(file, marker.id, "missing spike route destination");
        else
        {
            checkPosition(end->id, end->position);
            if (end->position.x == marker.position.x && end->position.z == marker.position.z)
                report.Report(file, marker.id, "same X/Z as " + end->id);
        }
    }
    if (!stars) report.Report(file, "Stars", "no stars to collect");
    const auto* eye = scene.FindMarker("CameraEye");
    const auto* target = scene.FindMarker("CameraTarget");
    if ((eye || target) && (!eye || !target || (eye->position - target->position).IsZero()))
        report.Report(file, "CameraEye/CameraTarget", "need two distinct points, using default camera");
}

inline void CheckRunHud(const toy::kit::HudLayout& hud, toy::kit::SceneDiagnostics& report)
{
    using toy::kit::HudSlotType;
    for (auto id : {"Score", "Goal", "Controls", "Deliver"}) report.RequireWidget(hud, id, HudSlotType::Text);
    for (auto id : {"Header", "Footer"}) report.RequireWidget(hud, id, HudSlotType::Panel);
    report.RequireWidget(hud, "Pulse", HudSlotType::Gauge);
}

} // namespace game_entry::StarRelay
