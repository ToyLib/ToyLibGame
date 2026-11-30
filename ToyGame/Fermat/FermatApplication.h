#pragma once

#include "Engine/Core/Application.h"

namespace toy {
class FixedCameraComponent;
}

namespace fermat {

class FermatFieldComponent;
class FermatHUD;

class FermatApplication final : public toy::Application
{
protected:
    void InitGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float deltaTime) override;

private:
    void ToggleAutoplay();
    void AimCamera();

    FermatFieldComponent* mField = nullptr;
    FermatHUD* mHUD = nullptr;
    toy::FixedCameraComponent* mCamera = nullptr;
    bool mAutoplay = false;
    Uint64 mDemoStarted = 0;
    int mDemoPhase = -1;
    float mYaw = -0.65f;
    float mPitch = 0.42f;
    float mDistance = 78.0f;
};

} // namespace fermat
