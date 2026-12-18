#pragma once

#include "GridSnake.h"
#include "ToyGen/ToyGen.h"

#include <array>
#include <optional>
#include <vector>

namespace ouroboros {

// Scene 1: a luminous trail chases its own tail, closes into a ring, then is eaten from the tail.
// Scene 2: a dotted snake closes into a ring and a Langton's ant fills the grid.
// Scene 3: bodies on slightly different orbits shear from one point into a ring, then gather again.
class Game final : public toygen::App
{
protected:
    const char* GetGameWindowTitle() const override { return "OUROBOROS"; }
    void InitGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float deltaTime) override;

private:
    static constexpr int Strands = 3;

    void Rebuild(double time, bool active);
    void InitOrbits();
    void RebuildOrbits(double time, bool active);

    toygen::Clock mClock;
    std::array<std::optional<toygen::Trail>, Strands> mTrails;
    toygen::ObjectVisual mHead;
    std::optional<toygen::OrbitCamera> mCamera;
    GridSnake mGridSnake;
    std::vector<toygen::ObjectVisual> mBodies;
    bool mOrbitsShown = false;
    float mYaw = 0.6f;
};

} // namespace ouroboros
