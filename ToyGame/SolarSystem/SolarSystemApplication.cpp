#include "SolarSystemApplication.h"

#include "Utils/JsonHelper.h"

#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <vector>

namespace solarsystem {
namespace {

constexpr float SunRadius = 3.6f;
constexpr toygen::OrbitView Overview{.pitch = 0.70f, .distance = 92.0f, .minDistance = 6.0f};
const Vector3 TextColor{0.75f, 0.85f, 0.98f};
constexpr float DegreesToRadians = std::numbers::pi_v<float> / 180.0f;
constexpr auto AppearancePath = "ToyGame/Settings/System/SolarSystem_Appearance.json";

float DisplayOrbit(const Planet& planet)
{
    return static_cast<float>(3.0 + 11.0 * std::sqrt(planet.orbitAU));
}

float DisplayRadius(const Planet& planet)
{
    return static_cast<float>(0.75 * std::pow(planet.radiusKm / 6371.0, 0.40));
}

Vector3 OrbitPoint(float radius, double radians)
{
    return Vector3{radius * static_cast<float>(std::cos(radians)), 0.0f,
            radius * static_cast<float>(std::sin(radians))};
}

std::vector<Vector3> OrbitLines()
{
    std::vector<Vector3> lines;
    constexpr int segments = 192;
    for (const auto& planet : Planets)
    {
        const auto radius = DisplayOrbit(planet);
        for (int i = 0; i < segments; ++i)
        {
            lines.push_back(OrbitPoint(radius, Tau * i / segments));
            lines.push_back(OrbitPoint(radius, Tau * (i + 1) / segments));
        }
    }
    return lines;
}

std::vector<Vector3> Stars(std::mt19937& random, int count, float size)
{
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    std::vector<Vector3> triangles;
    triangles.reserve(count * 3);
    for (int i = 0; i < count; ++i)
    {
        const float heading = static_cast<float>(Tau) * unit(random);
        const float y = 2.0f * unit(random) - 1.0f;
        const float horizontal = std::sqrt(std::max(0.0f, 1.0f - y * y));
        const Vector3 outward{horizontal * std::cos(heading), y, horizontal * std::sin(heading)};
        const Vector3 right{-std::sin(heading), 0.0f, std::cos(heading)};
        const Vector3 up = Vector3::Cross(outward, right);
        const Vector3 center = outward * 185.0f;
        triangles.push_back(center + up * size);
        triangles.push_back(center - up * size - right * size);
        triangles.push_back(center - up * size + right * size);
    }
    return triangles;
}

nlohmann::json LoadAppearance()
{
    std::error_code error;
    const bool exists = std::filesystem::exists(AppearancePath, error);
    if (error)
    {
        std::cerr << "[SolarSystem] " << AppearancePath << ": " << error.message() << '\n';
    }
    nlohmann::json config;
    if (exists && (!JsonHelper::LoadFromFile(AppearancePath, config) || !config.is_object()))
    {
        std::cerr << "[SolarSystem] Expected an object in " << AppearancePath
                  << "; using default appearances.\n";
        return {};
    }
    return config;
}

toygen::Appearance ReadAppearance(const nlohmann::json& config, const char* name,
                                  const Vector3& color, bool lit = true)
{
    toygen::Appearance appearance{.color = color, .lit = lit};
    const auto body = config.find(name);
    if (body == config.end())
    {
        return appearance;
    }
    if (!body->is_object())
    {
        std::cerr << "[SolarSystem] " << name << ": expected an appearance object.\n";
        return appearance;
    }
    const auto path = [&](const char* field) -> std::string {
        const auto value = body->find(field);
        if (value == body->end())
        {
            return {};
        }
        if (value->is_string())
        {
            return value->get<std::string>();
        }
        std::cerr << "[SolarSystem] " << name << '.' << field << ": expected a file path.\n";
        return {};
    };
    appearance.texturePath = path("texture");
    appearance.modelPath = path("model");
    return appearance;
}

} // namespace

void SolarSystemApplication::InitGame()
{
    SetAssetRoot("");
    const auto config = LoadAppearance();
    SetSceneStyle({.background = Vector3{0.007f, 0.011f, 0.028f},
                   .ambient = Vector3{0.26f, 0.28f, 0.34f}, .bloom = 0.48f});

    auto sphere = toygen::MakeSphere();
    mSun = &AddObject(Vector3::Zero, SunRadius);
    toygen::AttachVisual(*mSun, sphere, ReadAppearance(config, "Sun", Vector3{1.0f, 0.76f, 0.31f}, false));
    AddPointLight(Vector3::Zero, {.color = Vector3{1.0f, 0.94f, 0.83f}, .intensity = 1.6f,
                                  .radius = 90.0f, .linearFalloff = 0.004f});

    for (std::size_t i = 0; i < Planets.size(); ++i)
    {
        const auto& planet = Planets[i];
        auto& actor = AddObject(Vector3::Zero, DisplayRadius(planet));
        mBodies[i] = &actor;
        const auto& [r, g, b] = planet.color;
        const auto source = toygen::AttachVisual(actor, sphere,
            ReadAppearance(config, planet.name, Vector3{r, g, b}));
        if (i == SaturnIndex && source != toygen::VisualSource::Model)
        {
            mRings = &AddObject(Vector3::Zero, DisplayRadius(planet));
            constexpr std::array bands{std::pair{1.25f, 1.55f}, std::pair{1.61f, 1.87f},
                                       std::pair{1.92f, 2.20f}};
            for (std::size_t j = 0; j < bands.size(); ++j)
            {
                const auto& [inner, outer] = bands[j];
                const float shade = 0.94f - static_cast<float>(j) * 0.16f;
                toygen::AttachVisual(*mRings, toygen::MakeRing(inner, outer),
                    {.color = Vector3{shade, shade * 0.85f, shade * 0.65f}, .lit = false});
            }
        }

        mLabels[i] = AddLabel(Vector3::Zero, planet.name, TextColor);
    }

    mOrbits = AddLines(OrbitLines(), Vector3{0.18f, 0.25f, 0.38f});
    std::mt19937 random{825};
    AddTriangles(Stars(random, 2400, 0.20f), Vector3{0.36f, 0.43f, 0.60f}, 5, false);
    AddTriangles(Stars(random, 360, 0.36f), Vector3{0.72f, 0.80f, 0.98f}, 6, false);

    mCamera = AddOrbitCamera(Overview);
    AddHudText(Vector2{24.0f, 22.0f}, "SOLAR SYSTEM", Vector3{0.98f, 0.86f, 0.64f}, 28);
    mStatus = AddHudText(Vector2{24.0f, 60.0f}, "", TextColor);
    mDetails = AddHudText(Vector2{24.0f, 82.0f}, "", TextColor);
    AddHudText(Vector2{24.0f, 111.0f}, "Drag orbit  |  Wheel zoom  |  1-8 / right click select  |  F focus", TextColor);
    AddHudText(Vector2{24.0f, 133.0f}, "Space pause  |  -/= speed  |  O orbits  |  L labels  |  R reset", TextColor);
    Reset();
    UpdateScene();
}

void SolarSystemApplication::ProcessInput(const toy::InputState& input)
{
    if (Pressed(input, SDL_SCANCODE_R))
    {
        Reset();
        return;
    }
    if (Pressed(input, SDL_SCANCODE_SPACE))
    {
        mClock.TogglePause();
    }
    if (Pressed(input, SDL_SCANCODE_MINUS))
    {
        mClock.SetRate(std::max(0.125, mClock.Rate() / 2.0));
    }
    if (Pressed(input, SDL_SCANCODE_EQUALS))
    {
        mClock.SetRate(std::min(128.0, mClock.Rate() * 2.0));
    }
    if (Pressed(input, SDL_SCANCODE_O))
    {
        mShowOrbits = !mShowOrbits;
    }
    if (Pressed(input, SDL_SCANCODE_L))
    {
        mShowLabels = !mShowLabels;
    }
    for (std::size_t i = 0; i < Planets.size(); ++i)
    {
        if (Pressed(input, static_cast<SDL_Scancode>(SDL_SCANCODE_1 + i)))
        {
            mSelected = i;
        }
    }
    if (MousePressed(input, SDL_BUTTON_RIGHT))
    {
        if (const auto point = Pointer(input))
        {
            SelectPlanetAt(*point);
        }
    }
    auto view = mCamera->View();
    const float radius = DisplayRadius(Planets[mSelected]);
    if (Pressed(input, SDL_SCANCODE_F))
    {
        mFollow = !mFollow;
        view.distance = mFollow ? 7.0f + 3.0f * radius : Overview.distance;
    }
    view.minDistance = mFollow ? 1.0f + 2.5f * radius : Overview.minDistance;
    mCamera->SetView(view);
    mCamera->Navigate(input);
}

void SolarSystemApplication::SelectPlanetAt(const Vector2& point)
{
    float nearest = 24.0f * 24.0f;
    for (std::size_t i = 0; i < mBodies.size(); ++i)
    {
        const auto screen = Project(mBodies[i]->GetPosition());
        if (!screen)
        {
            continue;
        }
        const float dx = point.x - screen->x;
        const float dy = point.y - screen->y;
        const float squared = dx * dx + dy * dy;
        if (squared < nearest)
        {
            mSelected = i;
            nearest = squared;
        }
    }
}

void SolarSystemApplication::Reset()
{
    mClock.Reset();
    mSelected = 2;
    mFollow = false;
    mShowOrbits = mShowLabels = true;
    mCamera->SetView(Overview);
}

void SolarSystemApplication::UpdateGame(float deltaTime)
{
    mClock.Advance(deltaTime);
    UpdateScene();
}

void SolarSystemApplication::UpdateScene()
{
    const double days = mClock.Time() * DaysPerSecond;
    mSun->SetRotation(Quaternion(Vector3::UnitY, static_cast<float>(Phase(days, 25.4))));
    mOrbits->SetVisible(mShowOrbits);
    for (std::size_t i = 0; i < Planets.size(); ++i)
    {
        const auto& planet = Planets[i];
        const auto position = OrbitPoint(DisplayOrbit(planet), OrbitAngle(planet, days));
        const Quaternion tilt(Vector3::UnitZ, static_cast<float>(planet.tiltDegrees) * DegreesToRadians);
        const Quaternion spin(Vector3::UnitY, static_cast<float>(Phase(days, planet.rotationDays)));
        mBodies[i]->SetPosition(position);
        mBodies[i]->SetRotation(Quaternion::Concatenate(spin, tilt));
        mLabels[i]->Place(position + Vector3::UnitY * (DisplayRadius(planet) + 0.46f), mShowLabels);
        if (i == SaturnIndex && mRings)
        {
            mRings->SetPosition(position);
            mRings->SetRotation(tilt);
        }
    }
    AimCamera();
    RefreshHUD();
}

void SolarSystemApplication::AimCamera()
{
    const Vector3 target = mFollow ? mBodies[mSelected]->GetPosition() : Vector3::Zero;
    mCamera->Aim(target);
}

void SolarSystemApplication::RefreshHUD()
{
    const auto& planet = Planets[mSelected];
    std::ostringstream status;
    status << (mClock.IsPaused() ? "PAUSED" : "RUNNING") << "  |  " << mClock.Rate()
           << "x  |  Day " << std::fixed << std::setprecision(0) << mClock.Time() * DaysPerSecond
           << (mFollow ? "  |  FOCUSED" : "");
    mStatus->SetText(status.str());
    std::ostringstream details;
    details << planet.name << "  |  " << planet.orbitAU << " AU  |  Orbit " << planet.yearDays
            << " d  |  Spin " << std::abs(planet.rotationDays) << " d";
    if (planet.rotationDays < 0)
    {
        details << " retrograde";
    }
    mDetails->SetText(details.str());
}

} // namespace solarsystem
