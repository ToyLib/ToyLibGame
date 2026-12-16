#include "PlayerHud.h"
#include "../Actors/OnitaijiPlayer.h"

namespace onitaiji {

void BindPlayerHud(toy::kit::HudBindings& hud, const toy::kit::Character& player,
                   const PlayerControlBehavior& controls)
{
    using toy::kit::HudGauge;
    hud.BindGauge("PlayerHP", [&player](HudGauge& gauge, const Vector3& normal) {
        const int hp = player.GetHp(), maxHp = player.GetMaxHp();
        gauge.SetValue(hp, maxHp);
        gauge.SetColor(hp * 10 <= maxHp * 3 ? Vector3(.95f, .25f, .2f) : normal);
    });
    hud.BindGauge("PlayerMP", [&controls](HudGauge& gauge, const Vector3&) {
        const auto& mp = controls.Mp();
        gauge.SetValue(static_cast<int>(mp.Value()), static_cast<int>(mp.Max()));
    });
    hud.BindGauge("MagicCooldown", [&controls](HudGauge& gauge, const Vector3& normal) {
        gauge.SetRatio(controls.MagicProgress());
        const bool ready = gauge.Ratio() >= 1.f;
        gauge.SetColor(ready ? normal : Vector3(.55f, .45f, .25f));
        gauge.SetText(ready ? "OK" : "...");
    });
}

} // namespace onitaiji
