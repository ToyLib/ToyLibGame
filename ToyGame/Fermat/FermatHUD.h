#pragma once

#include "Engine/Core/Actor.h"
#include <array>
#include <string_view>

namespace toy {
class TextSpriteComponent;
}

namespace fermat {

class FermatFieldComponent;

class FermatHUD final : public toy::Actor
{
public:
    FermatHUD(toy::Application* app, const FermatFieldComponent& field);
    void Refresh(const FermatFieldComponent& field);
    void SetDemoPhase(std::string_view phase);
    void ToggleVisible();

private:
    std::array<toy::TextSpriteComponent*, 5> mText{};
    bool mVisible = true;
};

} // namespace fermat
