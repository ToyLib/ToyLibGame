#pragma once

#include "Engine/Core/Application.h"
#include <memory>

namespace particle_designer {
class ParticleDesigner final : public toy::Application
{
public:
    ParticleDesigner();
    ~ParticleDesigner() override;

private:
    const char* GetGameWindowTitle() const override { return "ToyKit Particle Designer"; }
    bool UsesEnvironmentShortcut() const override { return false; }
    void InitGame() override;
    void UpdateGame(float) override;
    void ShutdownGame() override;
    struct Workspace;
    std::unique_ptr<Workspace> mWorkspace;
};
}

namespace game_entry::ParticleDesigner {
using Application = particle_designer::ParticleDesigner;
inline constexpr int ListPriority = 30;
inline constexpr char DisplayName[] = "Particle Designer";
}
