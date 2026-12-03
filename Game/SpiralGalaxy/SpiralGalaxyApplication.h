#pragma once

#include "Engine/Core/Application.h"

#include <array>

namespace toy {
class FixedCameraComponent;
class TextSpriteComponent;
}

namespace spiralgalaxy {

class StarField;

class SpiralGalaxyApplication final : public toy::Application
{
protected:
    const char* GetGameWindowTitle() const override { return "Spiral Galaxy"; }
    void InitGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float deltaTime) override;

private:
    void StartFilm();
    void AimCamera();
    void RefreshHUD();

    StarField* mField = nullptr;
    toy::FixedCameraComponent* mCamera = nullptr;
    std::array<toy::TextSpriteComponent*, 3> mHUD{};
    bool mFilm = true;
    bool mPaused = false;
    float mTime = 0.0f;
    float mMorph = 0.0f;
    int mMorphDirection = 0;
    float mTarget = 0.0f;
    float mYaw = 0.0f;
    float mPitch = 1.569f;
    float mDistance = 87.0f;
};

} // namespace spiralgalaxy
