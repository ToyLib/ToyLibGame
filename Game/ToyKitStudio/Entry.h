#pragma once

#include "Engine/Core/Application.h"
#include <memory>

namespace studio {

class Studio final : public toy::Application
{
public:
    Studio();
    ~Studio() override;

private:
    const char* GetGameWindowTitle() const override { return "ToyKit Studio"; }
    void InitGame() override;
    void UpdateGame(float deltaTime) override;
    void ShutdownGame() override;

    struct Workspace;
    std::unique_ptr<Workspace> mWorkspace;
};

} // namespace studio

namespace game_entry::ToyKitStudio {
using Application = studio::Studio;
inline constexpr char DisplayName[] = "ToyKit Studio";
}
