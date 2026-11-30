#pragma once

#include "Engine/Core/Application.h"
#include <atomic>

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
    void ShutdownGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float deltaTime) override;

private:
    static bool SDLCALL WatchMouseWheel(void* userdata, SDL_Event* event);
    void ToggleAutoplay();
    void AimCamera();

    FermatFieldComponent* mField = nullptr;
    FermatHUD* mHUD = nullptr;
    toy::FixedCameraComponent* mCamera = nullptr;
    SDL_WindowID mWindowId = 0;
    bool mWatchingWheel = false;
    std::atomic<float> mWheelDelta{0.0f};
    bool mAutoplay = false;
    Uint64 mDemoStarted = 0;
    int mDemoPhase = -1;
    bool mDragging = false;
    float mMouseX = 0.0f;
    float mMouseY = 0.0f;
    float mYaw = -0.65f;
    float mPitch = 0.42f;
    float mDistance = 78.0f;
};

} // namespace fermat
