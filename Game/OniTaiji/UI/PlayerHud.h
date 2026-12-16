#pragma once

namespace toy::kit { class Character; class HudBindings; }

namespace onitaiji {

class PlayerControlBehavior;
void BindPlayerHud(toy::kit::HudBindings& hud, const toy::kit::Character& player,
                   const PlayerControlBehavior& controls);

} // namespace onitaiji
