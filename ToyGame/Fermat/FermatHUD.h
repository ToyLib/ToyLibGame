#pragma once

#include "Engine/Core/Actor.h"
#include <array>
#include <string_view>

namespace toy {
class TextSpriteComponent;
}

namespace fermat {

class FermatFieldComponent;
struct SearchSnapshot;

// 3D表示範囲の情報と、バックグラウンド探索の進捗を別々に表示する。
class FermatHUD final : public toy::Actor
{
public:
    FermatHUD(toy::Application* app, const FermatFieldComponent& field);
    void Refresh(const FermatFieldComponent& field);
    void RefreshSearch(const SearchSnapshot& snapshot);
    void SetDemoPhase(std::string_view phase);
    void SetTitleOpacity(float opacity);
    void ToggleVisible();

private:
    std::array<toy::TextSpriteComponent*, 6> mText{};
    bool mVisible = true;
};

} // namespace fermat
