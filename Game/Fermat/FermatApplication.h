#pragma once

#include "Engine/Core/Application.h"
#include "FermatCinematic.h"
#include "Math/SearchWorker.h"

#include <optional>

namespace toy {
class FixedCameraComponent;
class PulseComponent;
}

namespace fermat {

class FermatFieldComponent;
class FermatHUD;

// 入力、カメラ、自動演出を管理し、バックグラウンド探索の結果を画面と音に反映する。
class FermatApplication final : public toy::Application
{
protected:
    const char* GetGameWindowTitle() const override { return "FERMAT - The Infinite Search"; }
    void InitGame() override;
    void ShutdownGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float deltaTime) override;

private:
    void ToggleAutoplay();
    void SetExponent(unsigned exponent);
    void RefreshSearchHUD();
    void ResetSearch();
    void PlayDiscoveries();
    void AimCamera();

    FermatFieldComponent* mField = nullptr;
    FermatHUD* mHUD = nullptr;
    toy::PulseComponent* mPulses = nullptr;
    std::optional<SearchWorker> mSearch;
    Uint64 mSearchHUDUpdated = 0;
    Uint64 mNextPinAt = 0;
    bool mPinLoaded = false;
    toy::FixedCameraComponent* mCamera = nullptr;
    bool mAutoplay = false;
    Uint64 mDemoStarted = 0;
    std::optional<CinematicPhase> mDemoPhase;
    float mYaw = -0.65f;
    float mPitch = 0.42f;
    float mDistance = 78.0f;
};

} // namespace fermat
