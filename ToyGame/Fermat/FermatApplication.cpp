#include "FermatApplication.h"
#include "FermatFieldComponent.h"
#include "FermatHUD.h"
#include "FermatPulseComponent.h"
#include "Math/LatticePoints.h"

#include "Asset/AssetManager.h"
#include "Audio/SoundMixer.h"
#include "Camera/CameraManager.h"
#include "Camera/FixedCameraComponent.h"
#include "Engine/Runtime/InputSystem.h"
#include "Render/IRenderer.h"
#include "Render/LightingManager.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fermat {
namespace {

using LatticeMode = FermatFieldComponent::LatticeMode;
constexpr char PinSound[] = "pin.wav";
// The supplied sample lasts about 0.97 seconds.
constexpr Uint64 PinIntervalMs = 1'000;

} // namespace

void FermatApplication::InitGame()
{
    SDL_SetWindowTitle(GetSDLWindow(), "FERMAT - The Infinite Search");
    const Vector3 background{8.0f / 255.0f, 14.0f / 255.0f, 25.0f / 255.0f};
    auto* renderer = GetRenderer();
    renderer->SetClearColor(background);
    renderer->GetLightingManager()->SetFogInfo({.MaxDist = 220.0f, .MinDist = 58.0f, .Color = background});
    renderer->SetPostEffect({.stage0 = {toy::PostEffectType::Bloom, 0.32f}});
    SetEnableDebug(false);

    auto* assets = GetAssetManager();
    assets->SetAssetsPath("ToyGame/Assets/Fermat/");
    mPinLoaded = static_cast<bool>(assets->GetSoundEffect(PinSound));

    mField = CreateActor<toy::Actor>()->CreateComponent<FermatFieldComponent>();
    mPulses = CreateActor<toy::Actor>()->CreateComponent<FermatPulseComponent>();
    mHUD = CreateActor<FermatHUD>(*mField);
    mSearch.emplace(mField->GetExponent());
    RefreshSearchHUD();
    mCamera = CreateActor<toy::Actor>()->CreateComponent<toy::FixedCameraComponent>();
    AimCamera();
    GetCameraManager()->SetActiveCamera(mCamera);
}

void FermatApplication::ShutdownGame()
{
    mSearch.reset();
}

void FermatApplication::ProcessInput(const toy::InputState& input)
{
    if (input.Keyboard.GetKeyState(SDL_SCANCODE_TAB) == toy::EPressed)
    {
        ToggleAutoplay();
    }
    if (input.Keyboard.GetKeyState(SDL_SCANCODE_G) == toy::EPressed)
    {
        mField->ToggleGrid();
    }
    if (input.Keyboard.GetKeyState(SDL_SCANCODE_S) == toy::EPressed)
    {
        mField->ToggleSurface();
    }
    if (input.Keyboard.GetKeyState(SDL_SCANCODE_H) == toy::EPressed)
    {
        mHUD->ToggleVisible();
        RefreshSearchHUD();
    }
    if (input.Keyboard.GetKeyState(SDL_SCANCODE_SPACE) == toy::EPressed)
    {
        mSearch->TogglePause();
        RefreshSearchHUD();
    }
    if (input.Keyboard.GetKeyState(SDL_SCANCODE_R) == toy::EPressed)
    {
        ResetSearch();
    }

    if (mAutoplay)
    {
        return;
    }

    bool refreshHUD = false;
    for (unsigned exponent = math::MinExponent; exponent <= math::MaxExponent; ++exponent)
    {
        const auto key = static_cast<SDL_Scancode>(SDL_SCANCODE_2 + exponent - math::MinExponent);
        if (input.Keyboard.GetKeyState(key) == toy::EPressed)
        {
            SetExponent(exponent);
            refreshHUD = true;
            break;
        }
    }

    if (input.Keyboard.GetKeyState(SDL_SCANCODE_M) == toy::EPressed)
    {
        mField->CycleLatticeMode();
        refreshHUD = true;
    }
    if (refreshHUD)
    {
        mHUD->Refresh(*mField);
    }

    if (input.Mouse.GetButtonState(SDL_BUTTON_LEFT) == toy::EHeld)
    {
        const auto& delta = input.Mouse.GetDelta();
        mYaw -= delta.x * 0.006f;
        mPitch = std::clamp(mPitch + delta.y * 0.006f, -1.35f, 1.35f);
    }

    const float wheel = input.Mouse.GetWheelDelta().y;
    mDistance = std::clamp(mDistance * std::exp(-0.14f * wheel), 12.0f, 180.0f);
    AimCamera();
}

void FermatApplication::ToggleAutoplay()
{
    mAutoplay = !mAutoplay;
    if (mAutoplay)
    {
        mDemoStarted = SDL_GetTicks();
        mDemoPhase.reset();
    }
    else
    {
        mHUD->SetDemoPhase({});
        mHUD->SetTitleOpacity(1.0f);
        mField->SetPresentation(0.0f, 1.0f, 1.0f);
        mPulses->SetPresentationOpacity(1.0f);
    }
}

void FermatApplication::UpdateGame(float deltaTime)
{
    if (SDL_GetTicks() - mSearchHUDUpdated >= 250)
    {
        RefreshSearchHUD();
    }

    if (!mAutoplay)
    {
        PlayDiscoveries();
        return;
    }

    const auto presentation = SampleCinematic(SDL_GetTicks() - mDemoStarted);
    if (presentation.phase != mDemoPhase)
    {
        mField->SetLatticeMode(LatticeMode::NearSurface);
        if (!mDemoPhase && presentation.exponent == mField->GetExponent())
        {
            ResetSearch();
        }
        else
        {
            SetExponent(presentation.exponent);
        }
        mHUD->Refresh(*mField);
        mHUD->SetDemoPhase(presentation.title);
        mDemoPhase = presentation.phase;
    }
    mField->SetPresentation(presentation.surfaceMorph, presentation.latticeOpacity, presentation.exactOpacity);
    mHUD->SetTitleOpacity(presentation.titleOpacity);
    mPulses->SetPresentationOpacity(presentation.phase == CinematicPhase::Transition
        ? presentation.exactOpacity : 1.0f);
    PlayDiscoveries();

    const float ease = 1.0f - std::exp(-1.6f * deltaTime);
    mYaw = std::remainder(mYaw + presentation.orbitSpeed * deltaTime, 2.0f * std::numbers::pi_v<float>);
    mPitch += (presentation.pitch - mPitch) * ease;
    mDistance += (presentation.distance - mDistance) * ease;
    AimCamera();
}

void FermatApplication::SetExponent(unsigned exponent)
{
    if (exponent != mField->GetExponent())
    {
        mField->SetExponent(exponent);
        ResetSearch();
    }
}

void FermatApplication::ResetSearch()
{
    mSearch->Reset(mField->GetExponent());
    mPulses->Clear();
    RefreshSearchHUD();
}

void FermatApplication::PlayDiscoveries()
{
    const bool showNear = mField->GetLatticeMode() != LatticeMode::Exact;
    const Uint64 now = SDL_GetTicks();
    for (const auto& point : mSearch->TakeDiscoveries())
    {
        if ((point.exact || showNear) && point.a <= DisplayRange &&
            point.b <= DisplayRange && point.c <= DisplayRange)
        {
            mPulses->AddDiscovery(point);
            if (point.exact && mPinLoaded && now >= mNextPinAt)
            {
                GetSoundMixer()->PlaySoundEffect(PinSound);
                mNextPinAt = now + PinIntervalMs;
            }
        }
    }
}

void FermatApplication::RefreshSearchHUD()
{
    mHUD->RefreshSearch(mSearch->GetSnapshot());
    mSearchHUDUpdated = SDL_GetTicks();
}

void FermatApplication::AimCamera()
{
    constexpr float center = (DisplayRange + 1) * 0.5f;
    const Vector3 target{center, center, center};
    const float horizontal = mDistance * std::cos(mPitch);
    const Vector3 offset{horizontal * std::sin(mYaw),
                         mDistance * std::sin(mPitch),
                         -horizontal * std::cos(mYaw)};
    mCamera->LookAt(target + offset, target);
}

} // namespace fermat
