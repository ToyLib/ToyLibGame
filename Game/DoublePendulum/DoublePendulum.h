#pragma once

#include "Pendulum.h"
#include "ToyGen/ToyGen.h"

#include <array>
#include <vector>

namespace doublependulum {

class Game final : public toygen::App
{
protected:
    const char* GetGameWindowTitle() const override { return "DOUBLE PENDULUM"; }
    void InitGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float deltaTime) override;

private:
    void Reset();
    void UpdateScene();
    void RefreshTrails();

    std::array<Pendulum, 2> mPendulums;
    std::array<std::vector<Vector3>, 2> mHistory;
    static constexpr std::array PrimaryTrailOpacities{0.70f, 0.46f, 0.26f, 0.12f};
    std::array<std::array<std::optional<toygen::Lines>, PrimaryTrailOpacities.size()>, 2> mTrails;
    struct Rig
    {
        std::array<toygen::ObjectVisual, 2> bobs;
        std::array<toygen::ObjectVisual, 2> rods;
    };
    std::array<Rig, 2> mRigs;
    std::optional<toygen::OrbitCamera> mCamera;
    std::optional<toygen::HudText> mStatus;
    toygen::FixedStepper mStepper{Pendulum::StepSeconds, 48};
    unsigned mSteps = 0;
    bool mPaused = false;
    bool mSlow = false;
    bool mShowTrails = true;
    bool mShowComparison = true;
};

} // namespace doublependulum
