#pragma once

#include "Simulation.h"
#include "ToyGen/ToyGen.h"

#include <vector>

namespace langtonsant {

class Game final : public toygen::App
{
protected:
    const char* GetGameWindowTitle() const override { return "Langton's Ant 3D"; }
    void InitGame() override;
    void ShutdownGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float seconds) override;

private:
    struct AntPart
    {
        toygen::ObjectVisual visual;
        Vector3 offset;
        float yaw = 0.0f;
    };

    void Advance();
    void ResetSimulation(Mode mode);
    void SetViewCenter(Cell center);
    void RefreshVolume();
    void RefreshHud();

    Simulation mSimulation;
    std::optional<toygen::OrbitCamera> mCamera;
    std::optional<toygen::HudText> mStatus;
    std::optional<toygen::HudText> mRule;
    static constexpr std::size_t TrailLength = 72;
    toy::Actor* mGuide = nullptr;
    toy::Actor* mCursor = nullptr;
    toy::WireframeComponent* mGuideLines = nullptr;
    std::array<toygen::ObjectVisual, TrailLength> mTrail{};
    std::array<Cell, TrailLength> mTrailStarts{};
    std::vector<AntPart> mAnt;
    std::shared_ptr<toy::VertexArray> mTileMesh;
    std::array<std::vector<toygen::ObjectVisual>, 3> mTiles;
    Cell mViewCenter;
    Vector3 mDisplayPosition;
    Quaternion mRotation;
    Quaternion mDisplayRotation;
    double mStepBudget = 0.0;
    std::size_t mSpeed = 1;
    bool mPaused = false;
};

} // namespace langtonsant
