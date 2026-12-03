#include "VectorWing.h"

#include <numbers>
#include <string>

namespace vectorwing {
namespace {

Vector3 ToVector(Point point)
{
    return Vector3{point.x, point.y, point.z};
}

void AddTetrahedron(std::vector<Vector3>& mesh, const std::array<Point, 4>& vertices)
{
    Point center;
    for (const auto& vertex : vertices)
    {
        center = center + vertex * 0.25f;
    }
    constexpr int faces[][3] = {{0, 1, 2}, {0, 3, 1}, {1, 3, 2}, {2, 3, 0}};
    for (const auto& face : faces)
    {
        const auto a = ToVector(vertices[face[0]]);
        auto b = ToVector(vertices[face[1]]);
        auto c = ToVector(vertices[face[2]]);
        if (Vector3::Dot(Vector3::Cross(b - a, c - a), a - ToVector(center)) < 0.0f)
        {
            std::swap(b, c);
        }
        mesh.insert(mesh.end(), {a, b, c});
    }
}

std::shared_ptr<toy::VertexArray> MakeFighter()
{
    std::vector<Vector3> mesh;
    AddTetrahedron(mesh, {Point{0, 0, 2.2f}, {-0.53f, -0.25f, -1.4f},
                          {0.53f, -0.25f, -1.4f}, {0, 0.72f, -0.95f}});
    for (const float side : {-1.0f, 1.0f})
    {
        AddTetrahedron(mesh, {Point{side * 0.25f, 0.02f, 0.78f}, {side * 2.3f, -0.1f, -1.6f},
                              {side * 0.35f, -0.20f, -1.35f}, {side * 0.48f, 0.17f, -0.92f}});
    }
    return toygen::MakeFlatMesh(mesh);
}

std::shared_ptr<toy::VertexArray> MakeDrone()
{
    std::vector<Vector3> mesh;
    for (const float side : {-1.0f, 1.0f})
    {
        AddTetrahedron(mesh, {Point{0, 0, -1.1f}, {0, 0, 1.1f},
                              {side * 1.6f, 0, 0}, {0, 0.8f, 0}});
        AddTetrahedron(mesh, {Point{0, 0, -1.1f}, {0, 0, 1.1f},
                              {side * 1.6f, 0, 0}, {0, -0.8f, 0}});
    }
    return toygen::MakeFlatMesh(mesh);
}

void DrawEntity(const toygen::ObjectVisual& visual, const Entity& entity)
{
    if (entity.active)
    {
        visual.SetPosition(ToVector(entity.position));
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
    const auto down = [&](SDL_Scancode a, SDL_Scancode b) {
        return KeyDown(input, a) || KeyDown(input, b);
    };
    mHorizontal = static_cast<float>(down(SDL_SCANCODE_RIGHT, SDL_SCANCODE_D)) -
                  static_cast<float>(down(SDL_SCANCODE_LEFT, SDL_SCANCODE_A));
    mVertical = static_cast<float>(down(SDL_SCANCODE_UP, SDL_SCANCODE_W)) -
                static_cast<float>(down(SDL_SCANCODE_DOWN, SDL_SCANCODE_S));
    mFire = KeyDown(input, SDL_SCANCODE_SPACE);
}

void Game::UpdateGame(float seconds)
{
    if (!mPaused && mFlight.hull != 0)
    {
        mFlight.Step(seconds, mHorizontal, mVertical, mFire);
        mBank = std::lerp(mBank, -0.45f * mHorizontal, std::clamp(seconds * 8.0f, 0.0f, 1.0f));
    }
    Refresh();
}

void Game::Refresh()
{
    DrawEntity(mPlayer, {mFlight.player, mFlight.hull != 0});
    mPlayer.SetRotation(Quaternion(Vector3::UnitZ, mBank));
    mCamera->Aim(ToVector(mFlight.player * 0.43f + Point{0.0f, 0.0f, 7.0f}));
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
        DrawEntity(mMarkers[i], {{x[i % 4], -6.0f, z}, true});
    }
    mStatus->SetText("HULL " + std::to_string(mFlight.hull) + " / 3   HITS " + std::to_string(mFlight.hits));
    mMessage->SetText(mFlight.hull == 0 ? "FLIGHT ENDED  /  Enter to restart" : mPaused ? "PAUSED" : "");
}

} // namespace vectorwing
