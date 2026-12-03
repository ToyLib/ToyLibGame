#include "OrbHop.h"

#include "ToyGen/Scene3D.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace orbhop {
namespace {

constexpr float Radius = 0.45f;
constexpr float MoveSpeed = 6.5f;
constexpr float JumpSpeed = 9.0f;
constexpr float Gravity = 21.0f;
const Vector3 Ink{0.87f, 0.94f, 1.0f};
const Vector3 Gold{1.0f, 0.72f, 0.23f};

struct Platform
{
    Vector3 center;
    float halfWidth;
    float halfDepth;

    bool Contains(const Vector3& point) const
    {
        return std::abs(point.x - center.x) <= halfWidth &&
               std::abs(point.z - center.z) <= halfDepth;
    }
};

const std::array Platforms{
    Platform{Vector3{0, 0, 0}, 3.0f, 2.7f},
    Platform{Vector3{0, 0.45f, -6.1f}, 2.3f, 1.8f},
    Platform{Vector3{2.6f, 0.9f, -11.2f}, 2.1f, 1.7f},
    Platform{Vector3{-0.9f, 1.35f, -16.3f}, 2.2f, 1.8f},
    Platform{Vector3{0, 1.35f, -22.0f}, 3.0f, 2.2f},
};
const Vector3 Goal{0, 1.35f, -22.0f};

std::shared_ptr<toy::VertexArray> MakePlatform(const Platform& platform)
{
    const float x = platform.halfWidth;
    const float z = platform.halfDepth;
    const std::array<Vector3, 8> corners{{
        Vector3{-x, 0, -z}, Vector3{-x, 0, z}, Vector3{x, 0, z}, Vector3{x, 0, -z},
        Vector3{-x, -0.9f, -z}, Vector3{-x, -0.9f, z}, Vector3{x, -0.9f, z}, Vector3{x, -0.9f, -z},
    }};
    constexpr int faces[][4] = {
        {0, 1, 2, 3}, {1, 0, 4, 5}, {2, 1, 5, 6},
        {3, 2, 6, 7}, {0, 3, 7, 4}, {7, 6, 5, 4},
    };
    std::vector<Vector3> triangles;
    for (const auto& face : faces)
    {
        const auto& [a, b, c, d] = face;
        triangles.insert(triangles.end(), {corners[a], corners[b], corners[c],
                                           corners[a], corners[c], corners[d]});
    }
    // With ToyLib's +Z view space, outward-facing triangles need reversed indices.
    return toygen::MakeFlatMesh(triangles, /*reverseWinding=*/true);
}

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
        AddVisualObject(platform.center, 1, MakePlatform(platform), {.color = color});
    }

    const auto sphere = toygen::MakeSphere();
    mPlayer = AddVisualObject(Vector3::Zero, Radius, sphere, {.color = Vector3{0.26f, 0.98f, 0.80f}});
    mShadow = AddVisualObject(Vector3::Zero, 1, toygen::MakeRing(0.0f, Radius * 0.9f),
                              {.color = Vector3{0.08f, 0.13f, 0.23f}, .lit = false});
    for (auto& orb : mOrbs)
    {
        orb = AddVisualObject(Vector3::Zero, 0.28f, sphere, {.color = Gold, .lit = false});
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
    const auto down = [&](SDL_Scancode a, SDL_Scancode b) {
        return static_cast<float>(KeyDown(input, a) || KeyDown(input, b));
    };
    mMove = Vector3{down(SDL_SCANCODE_A, SDL_SCANCODE_LEFT) - down(SDL_SCANCODE_D, SDL_SCANCODE_RIGHT),
                    0,
                    down(SDL_SCANCODE_S, SDL_SCANCODE_DOWN) - down(SDL_SCANCODE_W, SDL_SCANCODE_UP)};
    if (mMove.LengthSq() > 1.0f)
    {
        mMove = Vector3::Normalize(mMove);
    }
    mJumpRequested = mJumpRequested || Pressed(input, SDL_SCANCODE_SPACE);
}

void Game::UpdateGame(float seconds)
{
    if (mWon || seconds <= 0.0f)
    {
        return;
    }

    if (mJumpRequested && mGrounded)
    {
        mVerticalSpeed = JumpSpeed;
        mGrounded = false;
    }
    mJumpRequested = false;

    // Bound physics steps so a slow frame cannot skip a landing or pickup.
    const int steps = static_cast<int>(std::ceil(seconds * 120.0f));
    const float dt = seconds / static_cast<float>(steps);
    for (int i = 0; i < steps && !mWon; ++i)
    {
        mTime += dt;
        const auto previous = mPosition;
        mPosition += mMove * (MoveSpeed * dt);
        mVerticalSpeed -= Gravity * dt;
        mPosition.y += mVerticalSpeed * dt;
        mGrounded = false;
        for (const auto& platform : Platforms)
        {
            const float top = platform.center.y;
            if (previous.y >= top && mPosition.y <= top && platform.Contains(mPosition))
            {
                mPosition.y = top;
                mVerticalSpeed = 0;
                mGrounded = true;
                break;
            }
        }
        if (mPosition.y < -5.0f)
        {
            Reset();
            break;
        }

        const auto playerCenter = mPosition + Vector3{0, Radius, 0};
        for (std::size_t orb = 0; orb < mOrbs.size(); ++orb)
        {
            constexpr float pickupDistance = Radius + 0.28f;
            mCollected[orb] = mCollected[orb] ||
                (OrbPosition(orb, mTime) - playerCenter).LengthSq() <= pickupDistance * pickupDistance;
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
        if (platform.Contains(mPosition) && mPosition.y >= platform.center.y)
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
