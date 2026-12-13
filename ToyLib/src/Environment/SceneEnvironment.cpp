#include "Environment/SceneEnvironment.h"
#include "Environment/WeatherManager.h"
#include "Engine/Core/Application.h"
#include "Engine/Core/Actor.h"
#include "Engine/Runtime/TimeOfDaySystem.h"
#include "Graphics/Light/PointLightComponent.h"
#include "Render/IRenderer.h"
#include "Utils/JsonHelper.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace toy {
namespace {
using Json = nlohmann::json;

void Require(bool valid, const char* key)
{
    if (!valid) throw std::invalid_argument(key);
}

float Number(const Json& value, float minimum = 0)
{
    Require(value.is_number(), "expected number");
    const float f = value.get<float>();
    Require(std::isfinite(f) && f >= minimum, "invalid number");
    return f;
}

Vector3 ReadVector(const Json& v, bool color = false)
{
    Require(v.is_array() && v.size() == 3, "expected 3 numbers");
    const float min = color ? 0.f : -std::numeric_limits<float>::max();
    return Vector3(Number(v[0], min), Number(v[1], min), Number(v[2], min));
}

EnvironmentDesc Decode(const Json& root)
{
    EnvironmentDesc d;
    const auto& time = root.at("time");
    auto readTime = [&](const char* key, int maximum)
    {
        const auto& n = time.at(key);
        Require(n.is_number_integer() && n >= 0 && n <= maximum, key);
        return n.get<int>();
    };
    d.hour = readTime("hour", 23);
    d.minute = readTime("minute", 59);
    d.running = time.at("running").get<bool>();
    d.timeScale = Number(time.at("timeScale"));
    Require(d.timeScale <= 86400, "timeScale");

    const auto& sky = root.at("weather");
    auto type = sky.at("type").get<std::string>();
    auto it = std::find(std::begin(WeatherNames), std::end(WeatherNames), type);
    Require(it != std::end(WeatherNames), "weather.type");
    d.weather = static_cast<WeatherType>(it - std::begin(WeatherNames));
    d.dome = sky.at("dome").get<bool>();
    d.overlay = sky.at("overlay").get<bool>();

    const auto& lighting = root.at("lighting");
    d.ambient = ReadVector(lighting.at("ambient"), true);
    const auto& sun = lighting.at("directional");
    d.sun.Position = ReadVector(sun.at("position"));
    d.sun.Target = ReadVector(sun.at("target"));
    Require(d.sun.Position != d.sun.Target, "directional position equals target");
    d.sun.DiffuseColor = ReadVector(sun.at("diffuse"), true);
    d.sun.SpecColor = ReadVector(sun.at("specular"), true);
    d.intensity = Number(sun.at("intensity"));
    const auto& fog = root.at("fog");
    d.fog.Color = ReadVector(fog.at("color"), true);
    d.fog.MinDist = Number(fog.at("near"));
    d.fog.MaxDist = Number(fog.at("far"));
    Require(d.fog.MaxDist > d.fog.MinDist, "fog range");

    const auto& lights = root.at("pointLights");
    Require(lights.is_array() && lights.size() <= kMaxScenePointLights, "pointLights");
    for (const auto& entry : lights)
    {
        auto& l = d.pointLights.emplace_back();
        l.name = entry.at("name").get<std::string>();
        l.enabled = entry.at("enabled").get<bool>();
        l.data.position = ReadVector(entry.at("position"));
        l.data.color = ReadVector(entry.at("color"), true);
        l.data.intensity = Number(entry.at("intensity"));
        l.data.radius = Number(entry.at("radius"));
        const auto& a = entry.at("attenuation");
        l.data.constant = Number(a.at("constant"), 0.001f);
        l.data.linear = Number(a.at("linear"));
        l.data.quadratic = Number(a.at("quadratic"));
    }
    return d;
}

Json Encode(const EnvironmentDesc& d)
{
    auto vec = [](const Vector3& v) { return Json::array({v.x, v.y, v.z}); };
    Json lights = Json::array();
    for (const auto& l : d.pointLights)
    {
        const auto& p = l.data;
        lights.push_back({{"name", l.name}, {"enabled", l.enabled}, {"position", vec(p.position)},
                          {"color", vec(p.color)}, {"intensity", p.intensity}, {"radius", p.radius},
                          {"attenuation", {{"constant", p.constant}, {"linear", p.linear}, {"quadratic", p.quadratic}}}});
    }
    const auto& s = d.sun;
    return {
        {"time", {{"hour", d.hour}, {"minute", d.minute}, {"running", d.running}, {"timeScale", d.timeScale}}},
        {"weather", {{"type", WeatherNames[static_cast<int>(d.weather)]}, {"dome", d.dome}, {"overlay", d.overlay}}},
        {"lighting", {{"ambient", vec(d.ambient)}, {"directional", {
            {"position", vec(s.Position)}, {"target", vec(s.Target)}, {"diffuse", vec(s.DiffuseColor)},
            {"specular", vec(s.SpecColor)}, {"intensity", d.intensity}}}}},
        {"fog", {{"color", vec(d.fog.Color)}, {"near", d.fog.MinDist}, {"far", d.fog.MaxDist}}},
        {"pointLights", lights}
    };
}

void ApplyLighting(LightingManager& lm, const EnvironmentDesc& d)
{
    lm.SetAmbientColor(d.ambient);
    lm.SetDirectionalLight(d.sun);
    lm.SetSunIntensity(d.intensity);
    lm.SetFogInfo(d.fog);
}
} // namespace

SceneEnvironment::SceneEnvironment(Application& app, WeatherManager& weather, std::string path)
    : mApp(app), mWeather(weather), mPath(std::move(path))
{
    auto lm = app.GetRenderer()->GetLightingManager();
    mPrevious.sun = lm->GetDirectionalLight();
    mPrevious.intensity = lm->GetSunIntensity();
    mPrevious.ambient = lm->GetAmbientColor();
    mPrevious.fog = lm->GetFogInfo();
    mPrevious.running = app.GetTimeOfDaySystem()->IsRunning();
    mPrevious.timeScale = app.GetTimeOfDaySystem()->GetTimeScale();
}

SceneEnvironment::~SceneEnvironment()
{
    ApplyLighting(*mApp.GetRenderer()->GetLightingManager(), mPrevious);
    mApp.GetTimeOfDaySystem()->SetRunning(mPrevious.running);
    mApp.GetTimeOfDaySystem()->SetTimeScale(mPrevious.timeScale);
}

void SceneEnvironment::Apply(bool setClock)
{
    const auto& d = mSettings;
    auto* clock = mApp.GetTimeOfDaySystem();
    if (setClock) clock->SetTime(d.hour, d.minute);
    clock->SetTimeScale(d.timeScale);
    clock->SetRunning(d.running);
    ApplyLighting(*mApp.GetRenderer()->GetLightingManager(), d);
    mWeather.SetLayers(d.dome, d.overlay);
    mWeather.ChangeWeather(d.weather);
}

bool SceneEnvironment::Reload()
{
    // 全項目の検証が済むまではプレビュー中の環境に触れない。
    try
    {
        std::ifstream in(mPath);
        if (!in) return false;
        const auto root = Json::parse(in);
        mSaved = Decode(root);
        mSource = root.dump();
    }
    catch (const std::exception& e)
    {
        SDL_Log("Environment %s: %s", mPath.c_str(), e.what());
        return false;
    }
    Reset();
    return true;
}

void SceneEnvironment::Reset()
{
    mLights.clear();
    mSettings = mSaved;
    mSettings.pointLights.clear();
    for (const auto& l : mSaved.pointLights) AddLight(l);
    Apply(true);
}

bool SceneEnvironment::Save()
{
    SyncLights();
    const auto tmp = mPath + ".tmp";
    std::error_code ec;
    if (std::filesystem::exists(tmp, ec) || ec) return false;
    try
    {
        std::ifstream in(mPath);
        if (!in) return false;
        auto root = Json::parse(in);
        in.close();
        if (root.dump() != mSource) return false;
        root.merge_patch(Encode(mSettings));
        Decode(root);
        std::ofstream out(tmp);
        if (!out) return false;
        out << root.dump(2) << '\n';
        out.close();
        if (out) std::filesystem::rename(tmp, mPath, ec);
        if (out && !ec)
        {
            mSaved = mSettings;
            mSource = root.dump();
            return true;
        }
        std::filesystem::remove(tmp, ec);
    }
    catch (const std::exception& e)
    {
        SDL_Log("Environment %s: %s", mPath.c_str(), e.what());
    }
    return false;
}

bool SceneEnvironment::AddLight(const EnvironmentLight& light)
{
    if (mLights.size() >= kMaxScenePointLights) return false;
    // 固定光源は更新不要。シーンが直接所有し、削除時に照明リストから即座に外す。
    auto actor = std::make_unique<Actor>(&mApp);
    actor->SetActorID(light.name);
    const auto& p = light.data;
    actor->SetPosition(p.position);
    auto* l = actor->CreateComponent<PointLightComponent>();
    l->SetEnabled(light.enabled);
    l->SetColor(p.color);
    l->SetIntensity(p.intensity);
    l->SetRadius(p.radius);
    l->SetConstant(p.constant);
    l->SetLinear(p.linear);
    l->SetQuadratic(p.quadratic);
    mSettings.pointLights.push_back(light);
    mLights.push_back(std::move(actor));
    return true;
}

void SceneEnvironment::RemoveLight(size_t index)
{
    if (index >= mLights.size()) return;
    mLights.erase(mLights.begin() + index);
    mSettings.pointLights.erase(mSettings.pointLights.begin() + index);
}

PointLightComponent* SceneEnvironment::Light(size_t index) const
{
    return mLights.at(index)->GetComponent<PointLightComponent>();
}

bool SceneEnvironment::Owns(const PointLightComponent* light) const
{
    return std::any_of(mLights.begin(), mLights.end(), [light](const auto& actor) {
        return actor.get() == light->GetOwner();
    });
}

void SceneEnvironment::SyncLights()
{
    for (size_t i = 0; i < mLights.size(); ++i)
    {
        const auto* l = Light(i);
        auto& entry = mSettings.pointLights[i];
        entry.name = mLights[i]->GetActorID();
        entry.enabled = l->IsEnabled();
        entry.data = {l->GetPosition(), l->GetColor(), l->GetIntensity(), l->GetConstant(),
                      l->GetLinear(), l->GetQuadratic(), l->GetRadius()};
    }
}

} // namespace toy
