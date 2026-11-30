#include "FermatApplication.h"
#include "FermatFieldComponent.h"
#include "FermatHUD.h"
#include "Math/LatticePoints.h"

#include "Camera/CameraManager.h"
#include "Camera/FixedCameraComponent.h"
#include "Engine/Runtime/InputSystem.h"
#include "Render/IRenderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace fermat {
namespace {

using LatticeMode = FermatFieldComponent::LatticeMode;

struct DemoPhase
{
    Uint64 endMilliseconds;
    unsigned exponent;
    LatticeMode mode;
    std::string_view title;
};

constexpr std::array DemoPhases{
    DemoPhase{6'000, 2, LatticeMode::Exact, "HARMONY"},
    DemoPhase{12'000, 2, LatticeMode::NearSurface, "INTEGER LATTICE"},
    DemoPhase{23'000, 3, LatticeMode::NearSurface, "SEARCH"},
    DemoPhase{30'000, 5, LatticeMode::NearSurface, "HIGHER POWERS"},
    DemoPhase{36'000, 8, LatticeMode::NearSurface, "HIGHER POWERS"},
};

} // namespace

void FermatApplication::InitGame()
{
    SDL_SetWindowTitle(GetSDLWindow(), "FERMAT - The Infinite Search");
    const Vector3 background{8.0f / 255.0f, 14.0f / 255.0f, 25.0f / 255.0f};
    GetRenderer()->SetClearColor(background);
    SetEnableDebug(false);

    mField = CreateActor<toy::Actor>()->CreateComponent<FermatFieldComponent>();
    mHUD = CreateActor<FermatHUD>(*mField);
    mCamera = CreateActor<toy::Actor>()->CreateComponent<toy::FixedCameraComponent>();
    AimCamera();
    GetCameraManager()->SetActiveCamera(mCamera);

    mWindowId = SDL_GetWindowID(GetSDLWindow());
    mWatchingWheel = SDL_AddEventWatch(&WatchMouseWheel, this);
    if (!mWatchingWheel)
    {
        SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "FERMAT: Could not watch mouse wheel: %s", SDL_GetError());
    }
}

void FermatApplication::ShutdownGame()
{
    if (mWatchingWheel)
    {
        SDL_RemoveEventWatch(&WatchMouseWheel, this);
        mWatchingWheel = false;
    }
}

bool SDLCALL FermatApplication::WatchMouseWheel(void* userdata, SDL_Event* event)
{
    auto& app = *static_cast<FermatApplication*>(userdata);
    if (event->type == SDL_EVENT_MOUSE_WHEEL && event->wheel.windowID == app.mWindowId)
    {
        const float direction = event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
        app.mWheelDelta.fetch_add(direction * event->wheel.y, std::memory_order_relaxed);
    }
    return true;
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
    }

    const float wheel = mWheelDelta.exchange(0.0f, std::memory_order_relaxed);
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
            mField->SetExponent(exponent);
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

    float x = 0.0f;
    float y = 0.0f;
    const auto mouseButtons = SDL_GetMouseState(&x, &y);
    const bool dragging = SDL_GetMouseFocus() == GetSDLWindow() &&
                          (mouseButtons & SDL_BUTTON_LMASK) != 0;
    if (dragging && mDragging)
    {
        mYaw -= (x - mMouseX) * 0.006f;
        mPitch = std::clamp(mPitch + (y - mMouseY) * 0.006f, -1.35f, 1.35f);
    }
    mDragging = dragging;
    mMouseX = x;
    mMouseY = y;

    mDistance = std::clamp(mDistance * std::exp(-0.14f * wheel), 12.0f, 180.0f);
    AimCamera();
}

void FermatApplication::ToggleAutoplay()
{
    mAutoplay = !mAutoplay;
    mDragging = false;
    if (mAutoplay)
    {
        mDemoStarted = SDL_GetTicks();
        mDemoPhase = -1;
    }
    else
    {
        mHUD->SetDemoPhase({});
    }
}

void FermatApplication::UpdateGame(float deltaTime)
{
    if (!mAutoplay)
    {
        return;
    }

    constexpr auto duration = DemoPhases.back().endMilliseconds;
    const auto elapsed = (SDL_GetTicks() - mDemoStarted) % duration;
    const auto phase = std::find_if(DemoPhases.begin(), DemoPhases.end(), [elapsed](const DemoPhase& step)
    {
        return elapsed < step.endMilliseconds;
    });
    const auto phaseIndex = static_cast<int>(phase - DemoPhases.begin());
    if (phaseIndex != mDemoPhase)
    {
        mField->SetLatticeMode(phase->mode);
        mField->SetExponent(phase->exponent);
        mHUD->Refresh(*mField);
        mHUD->SetDemoPhase(phase->title);
        mDemoPhase = phaseIndex;
    }

    const float cycle = static_cast<float>(elapsed) / duration * 2.0f * std::numbers::pi_v<float>;
    const float ease = 1.0f - std::exp(-1.6f * deltaTime);
    mYaw = std::remainder(mYaw + 0.19f * deltaTime, 2.0f * std::numbers::pi_v<float>);
    mPitch += (0.46f + 0.14f * std::sin(cycle) - mPitch) * ease;
    mDistance += (78.0f - 10.0f * std::sin(cycle) - mDistance) * ease;
    AimCamera();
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
