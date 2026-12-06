#include "DoublePendulum.h"

#include <algorithm>
#include <cstdio>
#include <numbers>
#include <vector>

namespace doublependulum {
namespace {

const Vector3 Cyan{0.24f, 0.91f, 0.94f};
const Vector3 Amber{1.0f, 0.62f, 0.25f};
const Vector3 Muted{0.62f, 0.73f, 0.83f};
constexpr float ComparisonOpacity = 0.48f;
constexpr float ComparisonTrailOpacity = 0.38f;
constexpr unsigned StepsPerTrailPoint = 16;
constexpr std::size_t TrailPoints = 241;

void PlaceRod(const toygen::ObjectVisual& rod, const Vector3& start, const Vector3& end)
{
    rod.SetPosition((start + end) * 0.5f);
    const Vector3 direction = Vector3::Normalize(end - start);
    const Vector3 axis = Vector3::Cross(Vector3::UnitY, direction);
    const float cosine = Vector3::Dot(Vector3::UnitY, direction);
    rod.SetRotation(axis.IsZero()
        ? Quaternion(Vector3::UnitX, cosine < 0.0f ? std::numbers::pi_v<float> : 0.0f)
        : Quaternion(Vector3::Normalize(axis), std::atan2(axis.Length(), cosine)));
}

} // namespace

void Game::InitGame()
{
    SetEnableDebug(false);
    SetSceneStyle({.background = Vector3{0.012f, 0.020f, 0.036f},
                   .ambient = Vector3{0.40f, 0.43f, 0.49f}, .bloom = 0.24f});
    AddPointLight(Vector3{3.0f, 5.0f, 4.0f},
                  {.color = Vector3{0.83f, 0.91f, 1.0f}, .intensity = 1.25f, .radius = 18.0f});

    std::vector<Vector3> grid;
    constexpr float floor = -4.1f;
    for (int i = -8; i <= 8; ++i)
    {
        const float offset = i * 0.5f;
        grid.insert(grid.end(), {Vector3{offset, floor, -4.0f}, Vector3{offset, floor, 4.0f},
                                Vector3{-4.0f, floor, offset}, Vector3{4.0f, floor, offset}});
    }
    AddLines(grid, Vector3{0.13f, 0.21f, 0.30f});

    AddSphere(Vector3::Zero, 0.14f, {.color = Muted});
    constexpr std::array lengths{Pendulum::UpperLength, Pendulum::LowerLength};
    constexpr std::array radii{0.19f, 0.24f};
    const auto sphere = toygen::MakeSphere();
    for (std::size_t i = 0; i < mRigs.size(); ++i)
    {
        const bool comparison = i == 1;
        const Vector3 color = comparison ? Amber : Cyan;
        const float thickness = comparison ? 0.027f : 0.053f;
        const float bobScale = comparison ? 0.62f : 1.0f;
        toygen::Appearance appearance{.lit = !comparison,
            .unlitStyle = {.opacity = ComparisonOpacity, .depthWrite = false, .cullBackFaces = true}};
        for (std::size_t joint = 0; joint < lengths.size(); ++joint)
        {
            appearance.color = joint == 0 ? color * 0.70f : color;
            mRigs[i].bobs[joint] = AddVisualObject(Vector3::Zero, radii[joint] * bobScale, sphere,
                                                  appearance);
            appearance.color = comparison ? Amber * 0.75f : Muted;
            mRigs[i].rods[joint] = AddVisualObject(Vector3::Zero, 1.0f,
                toygen::MakeBox(Vector3{thickness, lengths[joint], thickness}), appearance);
        }
    }

    const std::array trailColors{Cyan * 0.70f, Amber * 0.68f};
    constexpr std::array opacityScales{1.0f, ComparisonTrailOpacity / PrimaryTrailOpacities.front()};
    for (std::size_t i = 0; i < mTrails.size(); ++i)
    {
        for (std::size_t band = 0; band < mTrails[i].size(); ++band)
        {
            mTrails[i][band] = AddLines({}, trailColors[i], PrimaryTrailOpacities[band] * opacityScales[i]);
        }
    }

    mCamera = AddOrbitCamera({.yaw = 0.55f, .pitch = 0.30f, .distance = 12.0f,
                              .minDistance = 5.0f, .maxDistance = 26.0f});
    mCamera->Aim(Vector3{0.0f, -0.4f, 0.0f});
    AddHudText(Vector2{24.0f, 22.0f}, "DOUBLE PENDULUM", Cyan, 28);
    AddHudText(Vector2{24.0f, 57.0f}, "CYAN   Base pendulum", Cyan, 16);
    AddHudText(Vector2{24.0f, 80.0f}, "AMBER   First rod starts 0.1 deg further", Amber, 16);
    mStatus = AddHudText(Vector2{24.0f, 106.0f}, "", Muted, 16);
    AddHudText(Vector2{24.0f, 136.0f}, "Drag orbit  |  Wheel zoom  |  Space pause  |  S slow", Muted);
    AddHudText(Vector2{24.0f, 159.0f}, "R reset  |  T trails  |  C compare", Muted);
    Reset();
}

void Game::Reset()
{
    mPendulums[0].Reset();
    mPendulums[1].Reset(std::numbers::pi_v<float> / 1800.0f);
    mSteps = 0;
    mStepper.Reset();
    for (std::size_t i = 0; i < mHistory.size(); ++i)
    {
        mHistory[i].reserve(TrailPoints);
        mHistory[i].assign(1, mPendulums[i].lower);
    }
    RefreshTrails();
    UpdateScene();
}

void Game::ProcessInput(const toy::InputState& input)
{
    if (Pressed(input, SDL_SCANCODE_SPACE))
    {
        mPaused = !mPaused;
    }
    if (Pressed(input, SDL_SCANCODE_S))
    {
        mSlow = !mSlow;
    }
    if (Pressed(input, SDL_SCANCODE_T))
    {
        mShowTrails = !mShowTrails;
    }
    if (Pressed(input, SDL_SCANCODE_C))
    {
        mShowComparison = !mShowComparison;
    }
    if (Pressed(input, SDL_SCANCODE_R))
    {
        Reset();
    }

    mCamera->Navigate(input);
    mCamera->Aim(Vector3{0.0f, -0.4f, 0.0f});
}

void Game::UpdateGame(float deltaTime)
{
    bool sampled = false;
    if (!mPaused)
    {
        const double seconds = std::clamp(deltaTime, 0.0f, 0.10f) * (mSlow ? 0.25 : 1.0);
        const unsigned steps = mStepper.Advance(seconds);
        for (unsigned step = 0; step < steps; ++step)
        {
            for (auto& pendulum : mPendulums)
            {
                pendulum.Step();
            }
            if (++mSteps % StepsPerTrailPoint == 0)
            {
                sampled = true;
                for (std::size_t i = 0; i < mHistory.size(); ++i)
                {
                    auto& history = mHistory[i];
                    if (history.size() == TrailPoints)
                    {
                        history.erase(history.begin());
                    }
                    history.push_back(mPendulums[i].lower);
                }
            }
        }
    }
    if (sampled)
    {
        RefreshTrails();
    }
    UpdateScene();
}

void Game::RefreshTrails()
{
    constexpr std::size_t SegmentsPerBand =
        (TrailPoints - 1 + PrimaryTrailOpacities.size() - 1) / PrimaryTrailOpacities.size();
    for (std::size_t i = 0; i < mTrails.size(); ++i)
    {
        const std::span<const Vector3> points{mHistory[i]};
        std::size_t remaining = points.size() - 1;
        // Adjacent bands share the point where their line segments meet.
        for (auto& band : mTrails[i])
        {
            const std::size_t count = std::min(remaining, SegmentsPerBand);
            band->SetPolyline(points.subspan(remaining - count, count + 1));
            remaining -= count;
        }
    }
}

void Game::UpdateScene()
{
    const auto& main = mPendulums[0];
    const auto& comparison = mPendulums[1];
    for (std::size_t i = 0; i < mRigs.size(); ++i)
    {
        const auto& pendulum = mPendulums[i];
        const auto& rig = mRigs[i];
        const bool visible = i == 0 || mShowComparison;
        rig.bobs[0].SetPosition(pendulum.upper);
        rig.bobs[1].SetPosition(pendulum.lower);
        PlaceRod(rig.rods[0], Vector3::Zero, pendulum.upper);
        PlaceRod(rig.rods[1], pendulum.upper, pendulum.lower);
        for (std::size_t joint = 0; joint < rig.bobs.size(); ++joint)
        {
            rig.bobs[joint].SetVisible(visible);
            rig.rods[joint].SetVisible(visible);
        }
        for (auto& band : mTrails[i])
        {
            band->SetVisible(visible && mShowTrails);
        }
    }

    char status[112];
    const char* speed = mPaused ? "PAUSED" : mSlow ? "0.25x" : "1x";
    if (mShowComparison)
    {
        std::snprintf(status, sizeof(status), "%5.1f s   |   %s   |   TIP GAP  %.3f m",
                      mSteps * Pendulum::StepSeconds, speed, (main.lower - comparison.lower).Length());
    }
    else
    {
        std::snprintf(status, sizeof(status), "%5.1f s   |   %s", mSteps * Pendulum::StepSeconds, speed);
    }
    mStatus->SetText(status);
}

} // namespace doublependulum
