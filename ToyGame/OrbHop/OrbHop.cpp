#include "OrbHop.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace orbhop {
namespace {

constexpr float PlatformDepth = 0.9f;
constexpr float Radius = 0.45f;
constexpr float OrbRadius = 0.28f;
constexpr float MaxStepSeconds = 1.0f / 120.0f;
constexpr unsigned MaxSubsteps = 4;
constexpr float MoveSpeed = 6.5f;
constexpr float JumpSpeed = 9.0f;
constexpr float Gravity = 21.0f;
const Vector3 Ink{0.87f, 0.94f, 1.0f};
const Vector3 Gold{1.0f, 0.72f, 0.23f};

const std::array Platforms{
    toygen::PlatformTop{Vector3{0, 0, 0}, 3.0f, 2.7f},
    toygen::PlatformTop{Vector3{0, 0.45f, -6.1f}, 2.3f, 1.8f},
    toygen::PlatformTop{Vector3{2.6f, 0.9f, -11.2f}, 2.1f, 1.7f},
    toygen::PlatformTop{Vector3{-0.9f, 1.35f, -16.3f}, 2.2f, 1.8f},
    toygen::PlatformTop{Vector3{0, 1.35f, -22.0f}, 3.0f, 2.2f},
};
const Vector3 Goal{0, 1.35f, -22.0f};

Vector3 OrbPosition(std::size_t index, float time)
{
    const float hover = std::sin(time * 3.0f + static_cast<float>(index)) * 0.15f;
    return Platforms[index + 1].center + Vector3{0, 0.82f + hover, 0};
}

} // namespace

void Game::InitGame()
{
    SetEnableDebug(false);
    SetSceneStyle({.background = Vector3{0.035f, 0.065f, 0.13f},
                   .ambient = Vector3{0.48f, 0.49f, 0.57f}, .bloom = 0.15f});
    AddPointLight(Vector3{-4, 12, -10}, {.color = Vector3{0.8f, 0.9f, 1.0f}, .intensity = 1.4f, .radius = 50});
    mCamera = AddOrbitCamera({.pitch = 0.65f, .distance = 13.5f});

    for (std::size_t i = 0; i < Platforms.size(); ++i)
    {
        const auto& platform = Platforms[i];
        const Vector3 color = i % 2 == 0 ? Vector3{0.21f, 0.39f, 0.56f}
                                         : Vector3{0.29f, 0.34f, 0.58f};
        const auto size = Vector3{2 * platform.halfWidth, PlatformDepth, 2 * platform.halfDepth};
        const auto center = platform.center - Vector3{0, PlatformDepth * 0.5f, 0};
        AddVisualObject(center, 1, toygen::MakeBox(size), {.color = color});
    }

    const auto sphere = toygen::MakeSphere();
    mPlayer = AddVisualObject(Vector3::Zero, Radius, sphere, {.color = Vector3{0.26f, 0.98f, 0.80f}});
    mShadow = AddVisualObject(Vector3::Zero, 1, toygen::MakeRing(0.0f, Radius * 0.9f),
                              {.color = Vector3{0.08f, 0.13f, 0.23f}, .lit = false});
    for (auto& orb : mOrbs)
    {
        orb = AddVisualObject(Vector3::Zero, OrbRadius, sphere, {.color = Gold, .lit = false});
    }
    const auto ring = toygen::MakeRing(0.86f, 1.0f);
    AddVisualObject(Goal + Vector3{0, 0.025f, 0}, 1, ring, {.color = Vector3{0.42f, 0.53f, 0.66f}, .lit = false});
    mGate = AddVisualObject(Goal + Vector3{0, 0.04f, 0}, 1, ring,
                            {.color = Vector3{0.35f, 1.0f, 0.72f}, .lit = false});

    AddHudText(Vector2{24, 18}, "ORB HOP", Ink, 30);
    mStatus = AddHudText(Vector2{24, 58}, "", Gold, 19);
    mMessage = AddHudText(Vector2{24, 89}, "", Ink, 18);
    AddHudText(Vector2{24, 121}, "WASD / Arrows  Move   Space  Jump   R  Restart", Ink, 16);
    Reset();
    Refresh();
}

void Game::ProcessInput(const toy::InputState& input)
{
    if (Pressed(input, SDL_SCANCODE_R) || (mWon && Pressed(input, SDL_SCANCODE_RETURN)))
    {
        Reset();
    }
    const auto move = ReadMove2D(input);
    mMove = Vector3{-move.x, 0, -move.y};
    mJumpRequested = mJumpRequested || Pressed(input, SDL_SCANCODE_SPACE);
}

void Game::UpdateGame(float seconds)
{
    const auto [steps, dt] = toygen::PlanSubsteps(seconds, MaxStepSeconds, MaxSubsteps);
    if (mWon || steps == 0)
    {
        return;
    }

    if (mJumpRequested && mGrounded)
    {
        mVerticalSpeed = JumpSpeed;
        mGrounded = false;
    }
    mJumpRequested = false;

    for (unsigned i = 0; i < steps && !mWon; ++i)
    {
        mTime += dt;
        const auto previous = mPosition;
        mPosition += mMove * (MoveSpeed * dt);
        mVerticalSpeed -= Gravity * dt;
        mPosition.y += mVerticalSpeed * dt;
        mGrounded = false;
        if (const auto landing = toygen::FindLanding(previous, mPosition, Platforms))
        {
            mPosition.y = landing->position.y;
            mVerticalSpeed = 0;
            // Horizontal motion can carry the sphere off the edge after contact.
            mGrounded = Platforms[landing->platformIndex].ContainsXZ(mPosition);
        }
        if (mPosition.y < -5.0f)
        {
            Reset();
            break;
        }

        const auto playerCenter = mPosition + Vector3{0, Radius, 0};
        for (std::size_t orb = 0; orb < mOrbs.size(); ++orb)
        {
            mCollected[orb] = mCollected[orb] ||
                toygen::SpheresOverlap(playerCenter, Radius, OrbPosition(orb, mTime), OrbRadius);
        }
        mWon = mGrounded && (mPosition - Goal).LengthSq() <= 1.0f &&
               std::ranges::all_of(mCollected, [](bool collected) { return collected; });
    }
    Refresh();
}

void Game::Reset()
{
    mPosition = Vector3::Zero;
    mVerticalSpeed = 0;
    mTime = 0;
    mGrounded = true;
    mJumpRequested = false;
    mWon = false;
    mCollected.fill(false);
}

void Game::Refresh()
{
    mPlayer.SetPosition(mPosition + Vector3{0, Radius, 0});
    bool showShadow = false;
    for (const auto& platform : Platforms)
    {
        if (platform.ContainsXZ(mPosition) && mPosition.y >= platform.center.y)
        {
            mShadow.SetPosition(Vector3{mPosition.x, platform.center.y + 0.015f, mPosition.z});
            showShadow = true;
            break;
        }
    }
    mShadow.SetVisible(showShadow);
    mCamera->Aim(Vector3{mPosition.x * 0.65f, 0.8f, mPosition.z - 2.5f});

    for (std::size_t i = 0; i < mOrbs.size(); ++i)
    {
        mOrbs[i].SetPosition(OrbPosition(i, mTime));
        mOrbs[i].SetVisible(!mCollected[i]);
    }
    const auto count = std::ranges::count(mCollected, true);
    const bool gateOpen = static_cast<std::size_t>(count) == mOrbs.size();
    mGate.SetVisible(gateOpen);
    mStatus->SetText("ORBS  " + std::to_string(count) + " / " + std::to_string(mOrbs.size()));
    mMessage->SetText(mWon ? "COURSE CLEAR!   Enter to play again"
                          : gateOpen ? "Step into the green ring" : "Collect every orb to open the goal");
}

} // namespace orbhop
