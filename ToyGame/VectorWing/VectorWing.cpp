#include "VectorWing.h"

#include <numbers>
#include <string>

namespace vectorwing {
namespace {

void AddTetrahedron(std::vector<Vector3>& mesh, const std::array<Vector3, 4>& vertices)
{
    Vector3 center;
    for (const auto& vertex : vertices)
    {
        center = center + vertex * 0.25f;
    }
    constexpr int faces[][3] = {{0, 1, 2}, {0, 3, 1}, {1, 3, 2}, {2, 3, 0}};
    for (const auto& face : faces)
    {
        const auto a = vertices[face[0]];
        auto b = vertices[face[1]];
        auto c = vertices[face[2]];
        if (Vector3::Dot(Vector3::Cross(b - a, c - a), a - center) < 0.0f)
        {
            std::swap(b, c);
        }
        mesh.insert(mesh.end(), {a, b, c});
    }
}

std::shared_ptr<toy::VertexArray> MakeFighter()
{
    std::vector<Vector3> mesh;
    AddTetrahedron(mesh, {Vector3{0, 0, 2.2f}, Vector3{-0.53f, -0.25f, -1.4f},
                          Vector3{0.53f, -0.25f, -1.4f}, Vector3{0, 0.72f, -0.95f}});
    for (const float side : {-1.0f, 1.0f})
    {
        AddTetrahedron(mesh, {Vector3{side * 0.25f, 0.02f, 0.78f}, Vector3{side * 2.3f, -0.1f, -1.6f},
                              Vector3{side * 0.35f, -0.20f, -1.35f}, Vector3{side * 0.48f, 0.17f, -0.92f}});
    }
    return toygen::MakeFlatMesh(mesh);
}

std::shared_ptr<toy::VertexArray> MakeDrone()
{
    std::vector<Vector3> mesh;
    for (const float side : {-1.0f, 1.0f})
    {
        AddTetrahedron(mesh, {Vector3{0, 0, -1.1f}, Vector3{0, 0, 1.1f},
                              Vector3{side * 1.6f, 0, 0}, Vector3{0, 0.8f, 0}});
        AddTetrahedron(mesh, {Vector3{0, 0, -1.1f}, Vector3{0, 0, 1.1f},
                              Vector3{side * 1.6f, 0, 0}, Vector3{0, -0.8f, 0}});
    }
    return toygen::MakeFlatMesh(mesh);
}

void DrawEntity(const toygen::ObjectVisual& visual, const Entity& entity)
{
    if (entity.active)
    {
        visual.SetPosition(entity.position);
    }
    visual.SetVisible(entity.active);
}

} // namespace

void Game::InitGame()
{
    SetEnableDebug(false);
    SetSceneStyle({.background = Vector3{0.023f, 0.046f, 0.09f},
                   .ambient = Vector3{0.38f, 0.42f, 0.52f}, .bloom = 0.18f});
    AddPointLight(Vector3{-8.0f, 14.0f, -14.0f},
                  {.color = Vector3{0.65f, 0.83f, 1.0f}, .intensity = 1.35f, .radius = 145.0f});
    mCamera = AddOrbitCamera({.yaw = std::numbers::pi_v<float>, .pitch = 0.24f, .distance = 15.0f});

    mPlayer = AddVisualObject(Vector3::Zero, 1.0f, MakeFighter(), {.color = Vector3{0.26f, 0.78f, 0.94f}});
    const auto drone = MakeDrone();
    for (auto& enemy : mEnemies)
    {
        enemy = AddVisualObject(Vector3::Zero, 1.0f, drone, {.color = Vector3{1.0f, 0.44f, 0.29f}});
    }
    const auto sphere = toygen::MakeSphere();
    for (auto& shot : mShots)
    {
        shot = AddVisualObject(Vector3::Zero, 0.34f, sphere,
                               {.color = Vector3{0.83f, 1.0f, 0.46f}, .lit = false});
    }
    for (auto& marker : mMarkers)
    {
        marker = AddVisualObject(Vector3::Zero, 0.18f, drone,
                                 {.color = Vector3{0.18f, 0.42f, 0.63f}, .lit = false});
    }

    const Vector3 ink{0.81f, 0.92f, 1.0f};
    AddHudText(Vector2{24.0f, 18.0f}, "VECTOR WING", ink, 28);
    mStatus = AddHudText(Vector2{24.0f, 58.0f}, "", ink, 19);
    mMessage = AddHudText(Vector2{24.0f, 88.0f}, "", Vector3{1.0f, 0.63f, 0.35f}, 20);
    AddHudText(Vector2{24.0f, 120.0f}, "Arrows / WASD  Fly   Space  Fire   P  Pause   R  Restart", ink);
    Refresh();
}

void Game::ProcessInput(const toy::InputState& input)
{
    if (Pressed(input, SDL_SCANCODE_R) || (mFlight.hull == 0 && Pressed(input, SDL_SCANCODE_RETURN)))
    {
        mFlight.Reset();
        mPaused = false;
        mBank = 0.0f;
    }
    if (Pressed(input, SDL_SCANCODE_P) && mFlight.hull != 0)
    {
        mPaused = !mPaused;
    }
    mMove = ReadMove2D(input);
    mFire = KeyDown(input, SDL_SCANCODE_SPACE);
}

void Game::UpdateGame(float seconds)
{
    if (!mPaused && mFlight.hull != 0)
    {
        mFlight.Step(seconds, mMove.x, mMove.y, mFire);
        // Keep the same visual bank for horizontal and diagonal input.
        const float bankInput = std::clamp(mMove.x * std::numbers::sqrt2_v<float>, -1.0f, 1.0f);
        mBank = std::lerp(mBank, -0.45f * bankInput, std::clamp(seconds * 8.0f, 0.0f, 1.0f));
    }
    Refresh();
}

void Game::Refresh()
{
    DrawEntity(mPlayer, {mFlight.player, mFlight.hull != 0});
    mPlayer.SetRotation(Quaternion(Vector3::UnitZ, mBank));
    mCamera->Aim(mFlight.player * 0.43f + Vector3{0.0f, 0.0f, 7.0f});
    for (std::size_t i = 0; i < mEnemies.size(); ++i)
    {
        DrawEntity(mEnemies[i], mFlight.enemies[i]);
        if (mFlight.enemies[i].active)
        {
            mEnemies[i].SetRotation(Quaternion(Vector3::UnitZ, mFlight.elapsed + static_cast<float>(i)));
        }
    }
    for (std::size_t i = 0; i < mShots.size(); ++i)
    {
        DrawEntity(mShots[i], mFlight.shots[i]);
    }
    for (std::size_t i = 0; i < mMarkers.size(); ++i)
    {
        constexpr float length = 132.0f;
        const float travel = std::fmod(mFlight.elapsed * Flight::ScrollSpeed, length);
        const float z = std::fmod(length + 11.0f * static_cast<float>(i / 4) - travel, length) - 10.0f;
        constexpr float x[] = {-14.0f, -6.0f, 6.0f, 14.0f};
        DrawEntity(mMarkers[i], {Vector3{x[i % 4], -6.0f, z}, true});
    }
    mStatus->SetText("HULL " + std::to_string(mFlight.hull) + " / 3   HITS " + std::to_string(mFlight.hits));
    mMessage->SetText(mFlight.hull == 0 ? "FLIGHT ENDED  /  Enter to restart" : mPaused ? "PAUSED" : "");
}

} // namespace vectorwing
