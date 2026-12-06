#include "LangtonsAnt.h"

#include "Render/IRenderer.h"
#include "Render/LightingManager.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

namespace langtonsant {
namespace {

constexpr std::array Rates{2, 8, 32, 128, 512, 2048};
constexpr int GuideRadius = 12;
constexpr int TileRadius = 15;
constexpr int PlanarTileRadius = 40;
constexpr toygen::OrbitView DefaultView{.yaw = 0.78f, .pitch = 0.43f, .distance = 17.0f,
                                        .minDistance = 3.0f, .maxDistance = 32.0f};
constexpr toygen::OrbitView PlanarView{.yaw = 0.0f, .pitch = 1.46f, .distance = 34.0f,
                                       .minDistance = 3.0f, .maxDistance = 125.0f};
constexpr float PlanarGridHeight = -0.11f;
constexpr float QuarterTurn = std::numbers::pi_v<float> * 0.5f;
const Vector3 Ink{0.87f, 0.93f, 0.98f};
const Vector3 Amber{1.0f, 0.62f, 0.24f};
const Vector3 Teal{0.16f, 0.88f, 0.85f};
const std::array TileColors{Teal, Vector3{0.60f, 0.43f, 1.0f}, Vector3{1.0f, 0.29f, 0.53f}};
constexpr std::array StateLabels{"EMPTY", "CYAN", "VIOLET", "PINK"};
constexpr std::array TurnLabels{"TURN RIGHT", "PITCH UP", "PITCH DOWN", "TURN LEFT", "CYCLE AXES"};

Vector3 ToWorld(Cell cell)
{
    return Vector3{static_cast<float>(cell.x), static_cast<float>(cell.y), static_cast<float>(cell.z)};
}

void AddBoxEdges(std::vector<Vector3>& endpoints, float edge)
{
    for (const float a : {-edge, edge})
    {
        for (const float b : {-edge, edge})
        {
            endpoints.insert(endpoints.end(), {Vector3{-edge, a, b}, Vector3{edge, a, b},
                                              Vector3{a, -edge, b}, Vector3{a, edge, b},
                                              Vector3{a, b, -edge}, Vector3{a, b, edge}});
        }
    }
}

std::vector<Vector3> MakeGuide()
{
    std::vector<Vector3> endpoints;
    AddBoxEdges(endpoints, GuideRadius);
    // Small crosses give depth cues throughout the volume without covering the voxels.
    constexpr float mark = 0.034f;
    for (int y = -GuideRadius; y <= GuideRadius; y += 2)
    {
        for (int z = -GuideRadius; z <= GuideRadius; z += 2)
        {
            for (int x = -GuideRadius; x <= GuideRadius; x += 2)
            {
                const auto point = ToWorld({x, y, z});
                for (const auto& axis : {Vector3::UnitX, Vector3::UnitY, Vector3::UnitZ})
                {
                    endpoints.insert(endpoints.end(), {point - axis * mark, point + axis * mark});
                }
            }
        }
    }
    return endpoints;
}

std::vector<Vector3> MakePlanarGuide()
{
    std::vector<Vector3> endpoints;
    const float edge = PlanarTileRadius + 0.5f;
    for (int i = -PlanarTileRadius; i <= PlanarTileRadius + 1; ++i)
    {
        const float offset = i - 0.5f;
        endpoints.insert(endpoints.end(), {Vector3{offset, PlanarGridHeight, -edge},
                                           Vector3{offset, PlanarGridHeight, edge},
                                           Vector3{-edge, PlanarGridHeight, offset},
                                           Vector3{edge, PlanarGridHeight, offset}});
    }
    return endpoints;
}

std::vector<Vector3> MakeCursor(bool planar)
{
    std::vector<Vector3> endpoints;
    constexpr float edge = 0.49f;
    if (planar)
    {
        constexpr float height = PlanarGridHeight + 0.03f;
        const Vector3 a{-edge, height, -edge}, b{edge, height, -edge};
        const Vector3 c{edge, height, edge}, d{-edge, height, edge};
        endpoints = {a, b, b, c, c, d, d, a};
    }
    else
    {
        AddBoxEdges(endpoints, edge);
    }
    return endpoints;
}

Quaternion TurnRotation(Turn turn)
{
    switch (turn)
    {
    case Turn::Right:     return Quaternion(Vector3::UnitY, QuarterTurn);
    case Turn::PitchUp:   return Quaternion(Vector3::UnitX, -QuarterTurn);
    case Turn::PitchDown: return Quaternion(Vector3::UnitX, QuarterTurn);
    case Turn::Left:      return Quaternion(Vector3::UnitY, -QuarterTurn);
    case Turn::CycleAxes:
        return Quaternion(Vector3::Normalize(Vector3{1, 1, 1}), std::numbers::pi_v<float> * 2.0f / 3.0f);
    }
    return Quaternion::Identity;
}

} // namespace

void Game::InitGame()
{
    SetEnableDebug(false);
    SetSceneStyle({.background = Vector3{0.023f, 0.036f, 0.052f},
                   .ambient = Vector3{0.43f, 0.49f, 0.54f}});
    GetRenderer()->GetLightingManager()->SetDirectionalLight({
        .Position = Vector3{-4, 8, 3},
        .DiffuseColor = Vector3{0.70f, 0.64f, 0.53f},
        .SpecColor = Vector3{0.16f, 0.16f, 0.16f},
    });
    mCamera = AddOrbitCamera(DefaultView);
    mGuide = AddLines(MakeGuide(), Vector3{0.18f, 0.28f, 0.40f});

    mCursor = AddLines(MakeCursor(false), Amber);

    mTileMesh = toygen::MakeBox(Vector3{0.58f, 0.58f, 0.58f});
    const auto trailMesh = toygen::MakeBox(Vector3{0.044f, 0.044f, 1.0f});
    for (std::size_t i = 0; i < mTrail.size(); ++i)
    {
        const auto color = Vector3::Lerp(Vector3{0.19f, 0.37f, 0.48f}, Amber,
                                        1.0f - static_cast<float>(i) / mTrail.size());
        mTrail[i] = AddVisualObject(Vector3::Zero, 1, trailMesh, {.color = color, .lit = false});
    }

    const auto sphere = toygen::MakeSphere();
    const auto leg = toygen::MakeBox(Vector3{0.30f, 0.043f, 0.048f});
    const auto antenna = toygen::MakeBox(Vector3{0.038f, 0.040f, 0.20f});
    const auto addPart = [this](const std::shared_ptr<toy::VertexArray>& mesh, float scale,
                                Vector3 offset, Vector3 color, float yaw = 0.0f)
    {
        mAnt.push_back({AddVisualObject(Vector3::Zero, scale, mesh, {.color = color}), offset - Vector3::UnitY * 0.36f, yaw});
    };
    addPart(sphere, 0.225f, Vector3{0, 0.39f, -0.29f}, Vector3{0.96f, 0.32f, 0.088f});
    addPart(sphere, 0.138f, Vector3{0, 0.36f, 0.0f}, Amber);
    addPart(sphere, 0.161f, Vector3{0, 0.37f, 0.235f}, Amber);
    for (const float side : {-1.0f, 1.0f})
    {
        for (int row = -1; row <= 1; ++row)
        {
            addPart(leg, 1, Vector3{side * 0.23f, 0.25f, row * 0.14f},
                    Amber, -side * row * 0.48f);
        }
        addPart(antenna, 1, Vector3{side * 0.112f, 0.42f, 0.393f}, Amber, side * 0.48f);
        addPart(sphere, 0.036f, Vector3{side * 0.11f, 0.435f, 0.326f},
                Vector3{0.065f, 0.042f, 0.035f});
    }

    AddHudText(Vector2{28, 23}, "LANGTON'S ANT", Ink, 32);
    mStatus = AddHudText(Vector2{30, 70}, "", Ink, 17);
    mRule = AddHudText(Vector2{30, 100}, "", Teal, 17);
    AddHudText(Vector2{30, 138}, "2  XZ plane   3  3D grid   H  3D rule   R  Reset", Ink, 15);
    AddHudText(Vector2{30, 161}, "DRAG  Orbit   WHEEL  Zoom   F  Center on ant   C  Reset view   G  Grid", Ink, 15);
    AddHudText(Vector2{30, 184}, "SPACE  Pause   N  Step   UP/DOWN  Speed", Ink, 15);
    RefreshVolume();
    RefreshHud();
}

void Game::ShutdownGame()
{
    mTileMesh.reset();
}

void Game::ProcessInput(const toy::InputState& input)
{
    mCamera->Navigate(input);
    if (Pressed(input, SDL_SCANCODE_C))
    {
        mCamera->SetView(mSimulation.IsPlanar() ? PlanarView : DefaultView);
        SetViewCenter({});
    }
    else if (Pressed(input, SDL_SCANCODE_F))
    {
        SetViewCenter(mSimulation.Position());
    }
    if (Pressed(input, SDL_SCANCODE_G))
    {
        mShowGuide = !mShowGuide;
        mGuide->SetVisible(mShowGuide);
    }

    if (Pressed(input, SDL_SCANCODE_2) && !mSimulation.IsPlanar())
    {
        ResetSimulation(Mode::Planar);
        return;
    }
    if (Pressed(input, SDL_SCANCODE_3) && mSimulation.IsPlanar())
    {
        ResetSimulation(mSpatialMode);
        return;
    }
    if (Pressed(input, SDL_SCANCODE_H) && !mSimulation.IsPlanar())
    {
        mSpatialMode = mSpatialMode == Mode::Highway ? Mode::Standard : Mode::Highway;
        ResetSimulation(mSpatialMode);
        return;
    }
    if (Pressed(input, SDL_SCANCODE_R))
    {
        ResetSimulation(mSimulation.GetMode());
        return;
    }
    if (Pressed(input, SDL_SCANCODE_SPACE))
    {
        mPaused = !mPaused;
        mStepBudget = 0;
        RefreshHud();
    }
    if (Pressed(input, SDL_SCANCODE_N))
    {
        mPaused = true;
        mStepBudget = 0;
        Advance();
        RefreshVolume();
        RefreshHud();
    }
    if (Pressed(input, SDL_SCANCODE_UP))
    {
        mSpeed = std::min(mSpeed + 1, Rates.size() - 1);
        RefreshHud();
    }
    if (Pressed(input, SDL_SCANCODE_DOWN) && mSpeed > 0)
    {
        --mSpeed;
        RefreshHud();
    }
}

void Game::ResetSimulation(Mode mode)
{
    const bool wasPlanar = mSimulation.IsPlanar();
    mSimulation = Simulation(mode);
    const bool planar = mSimulation.IsPlanar();
    if (planar != wasPlanar)
    {
        mCamera->SetView(planar ? PlanarView : DefaultView);
        mGuide->SetEndpoints(planar ? MakePlanarGuide() : MakeGuide());
        mCursor->SetEndpoints(MakeCursor(planar));
    }
    mStepBudget = 0;
    mDisplayPosition = Vector3::Zero;
    mRotation = Quaternion::Identity;
    mDisplayRotation = Quaternion::Identity;
    SetViewCenter({});
    RefreshHud();
}

void Game::UpdateGame(float seconds)
{
    if (!mPaused)
    {
        mStepBudget += std::clamp(seconds, 0.0f, 0.1f) * Rates[mSpeed];
        const auto steps = static_cast<int>(mStepBudget);
        if (steps > 0)
        {
            for (int i = 0; i < steps; ++i)
            {
                Advance();
            }
            mStepBudget -= steps;
            RefreshVolume();
            RefreshHud();
        }
    }

    const float blend = 1.0f - std::exp(-24.0f * std::max(seconds, 0.0f));
    mDisplayPosition = Vector3::Lerp(mDisplayPosition, ToWorld(mSimulation.Position()), blend);
    mDisplayRotation = Quaternion::Slerp(mDisplayRotation, mRotation, blend);
    for (const auto& part : mAnt)
    {
        part.visual.SetPosition(mDisplayPosition + Vector3::Transform(part.offset, mDisplayRotation));
        part.visual.SetRotation(Quaternion::Concatenate(Quaternion(Vector3::UnitY, part.yaw),
                                                        mDisplayRotation));
    }
    mCamera->Aim(ToWorld(mViewCenter));
}

void Game::Advance()
{
    mTrailStarts[mSimulation.Steps() % TrailLength] = mSimulation.Position();
    const auto turn = mSimulation.Step();
    mRotation = Quaternion::Normalize(Quaternion::Concatenate(TurnRotation(turn), mRotation));
}

void Game::SetViewCenter(Cell center)
{
    mViewCenter = center;
    const auto snap = [](std::int64_t axis) { return axis - axis % 2; };
    const auto gridCenter = mSimulation.IsPlanar()
        ? center : Cell{snap(center.x), snap(center.y), snap(center.z)};
    mGuide->SetPosition(ToWorld(gridCenter));
    RefreshVolume();
}

void Game::RefreshVolume()
{
    const auto antCell = mSimulation.Position();
    mCursor->SetPosition(ToWorld(antCell));
    const bool planar = mSimulation.IsPlanar();
    const int horizontalRadius = planar ? PlanarTileRadius : TileRadius;
    const int heightRadius = planar ? 0 : TileRadius;
    const Vector3 tileOffset{0.0f, planar ? PlanarGridHeight - 0.28f : 0.0f, 0.0f};

    std::array<std::size_t, 3> counts{};
    const auto showTile = [&](Cell cell, std::size_t state)
    {
        if (state == 0 || cell == antCell)
        {
            return;
        }
        auto& tiles = mTiles[state - 1];
        auto& count = counts[state - 1];
        if (count == tiles.size())
        {
            tiles.push_back(AddVisualObject(Vector3::Zero, 1, mTileMesh, {.color = TileColors[state - 1]}));
        }
        tiles[count].SetPosition(ToWorld(cell) + tileOffset);
        tiles[count++].SetVisible(true);
    };
    const auto& painted = mSimulation.PaintedCells();
    const auto width = 2 * horizontalRadius + 1;
    if (painted.size() < width * width * (2 * heightRadius + 1))
    {
        for (const auto& [cell, state] : painted)
        {
            if (std::abs(cell.x - mViewCenter.x) <= horizontalRadius &&
                std::abs(cell.y - mViewCenter.y) <= heightRadius &&
                std::abs(cell.z - mViewCenter.z) <= horizontalRadius)
            {
                showTile(cell, state);
            }
        }
    }
    else
    {
        for (int y = -heightRadius; y <= heightRadius; ++y)
        {
            for (int z = -horizontalRadius; z <= horizontalRadius; ++z)
            {
                for (int x = -horizontalRadius; x <= horizontalRadius; ++x)
                {
                    const auto cell = mViewCenter + Cell{x, y, z};
                    showTile(cell, mSimulation.StateAt(cell));
                }
            }
        }
    }
    for (std::size_t state = 0; state < mTiles.size(); ++state)
    {
        auto& tiles = mTiles[state];
        for (std::size_t i = counts[state]; i < tiles.size(); ++i)
        {
            tiles[i].SetVisible(false);
        }
    }

    auto end = antCell;
    const auto steps = mSimulation.Steps();
    const auto trailCount = std::min<std::uint64_t>(steps, TrailLength);
    for (std::size_t i = 0; i < mTrail.size(); ++i)
    {
        const auto& segment = mTrail[i];
        segment.SetVisible(i < trailCount);
        if (i < trailCount)
        {
            const auto start = mTrailStarts[(steps - 1 - i) % TrailLength];
            const auto from = ToWorld(start);
            const auto to = ToWorld(end);
            segment.SetPosition((from + to) * 0.5f);
            if (start.x != end.x)
            {
                segment.SetRotation(Quaternion(Vector3::UnitY, QuarterTurn));
            }
            else if (start.y != end.y)
            {
                segment.SetRotation(Quaternion(Vector3::UnitX, QuarterTurn));
            }
            else
            {
                segment.SetRotation(Quaternion::Identity);
            }
            end = start;
        }
    }
}

void Game::RefreshHud()
{
    const auto cell = mSimulation.Position();
    const bool planar = mSimulation.IsPlanar();
    const char* mode = planar ? "2D / XZ" : mSimulation.GetMode() == Mode::Highway
        ? "3D / HIGHWAY" : "3D / STANDARD";
    const std::string position = (planar ? "XZ (" : "XYZ (") + std::to_string(cell.x) + ", "
        + (planar ? std::string{} : std::to_string(cell.y) + ", ") + std::to_string(cell.z) + ")";
    mStatus->SetText(std::string(mode) + (mPaused ? "   PAUSED" : "   RUNNING")
                     + "   STEP " + std::to_string(mSimulation.Steps())
                     + "   " + position
                     + "   " + std::to_string(Rates[mSpeed]) + " STEPS/S");
    const auto state = mSimulation.StateAt(cell);
    const auto turn = static_cast<std::size_t>(mSimulation.NextTurn());
    mRule->SetText(std::string(StateLabels[state]) + "  >  " + TurnLabels[turn]
                   + "  >  " + StateLabels[(state + 1) % mSimulation.StateCount()]);
}

} // namespace langtonsant
