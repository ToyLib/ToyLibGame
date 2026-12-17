#include "KitParticle/ParticleJson.h"
#include "Graphics/Effect/ParticleComponent.h"
#include "KitStudio/StudioPaths.h"
#include "EnvironmentJson.h"
#include "KitScene/SceneDesc.h"
#include "Environment/WeatherManager.h"
#include "Engine/Core/Application.h"
#include "Engine/Core/Actor.h"
#include "Environment/TimeOfDaySystem.h"
#include "Graphics/Light/PointLightComponent.h"
#include "Render/IRenderer.h"
#include "Utils/JsonHelper.h"
#include "Asset/AssetManager.h"
#include "Audio/SoundMixer.h"
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <limits>
#include <fstream>
#include <stdexcept>

namespace toy::kit {
namespace {
using Json = nlohmann::json;

void Require(bool valid, const char* key)
{
    if (!valid)
    {
        throw std::invalid_argument(key);
    }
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

EnvironmentStage ReadStage(const Json& value)
{
    EnvironmentStage stage;
    const auto name = value.at("type").get<std::string>();
    const auto it = std::find(std::begin(PostEffectNames), std::end(PostEffectNames), name);
    Require(it != std::end(PostEffectNames), "postEffect type");
    stage.effect.type = static_cast<PostEffectType>(it - std::begin(PostEffectNames));
    auto strength = [](const Json& v) {
        const float f = Number(v);
        Require(f <= 1, "postEffect intensity");
        return f;
    };
    if (value.contains("animation"))
    {
        const auto& a = value.at("animation");
        stage.animate = true;
        stage.start = strength(a.at("start"));
        stage.end = strength(a.at("end"));
        stage.duration = Number(a.at("duration"));
        Require(stage.duration > 0, "postEffect duration");
        stage.loop = a.value("loop", false);
        stage.pingPong = a.value("pingPong", false);
    }
    else
    {
        stage.effect.intensity = strength(value.at("intensity"));
    }
    return stage;
}

Json WriteStage(const EnvironmentStage& s)
{
    Json value = {{"type", PostEffectNames[static_cast<int>(s.effect.type)]}};
    if (s.animate)
    {
        value["animation"] = {{"start", s.start}, {"end", s.end}, {"duration", s.duration},
                              {"loop", s.loop}, {"pingPong", s.pingPong}};
    }
    else
    {
        value["intensity"] = s.effect.intensity;
    }
    return value;
}

} // namespace

EnvironmentDesc detail::DecodeEnvironment(const Json& root)
{
    EnvironmentDesc d;
    if (root.contains("particles"))
    {
        root.at("particles").get_to(d.particles);
    }
    if (root.contains("bgm"))
    {
        const auto& b = root.at("bgm");
        const auto mode = b.at("mode").get<std::string>();
        const auto it = std::find(std::begin(BGMModeNames), std::end(BGMModeNames), mode);
        Require(it != std::end(BGMModeNames), "bgm.mode");
        d.bgm.mode = static_cast<BGMMode>(it - std::begin(BGMModeNames));
        d.bgm.file = b.value("file", std::string{});
        if (d.bgm.mode == BGMMode::Play || !d.bgm.file.empty())
        {
            const std::filesystem::path path(d.bgm.file);
            const auto folder = std::filesystem::path(StudioPaths::BGM);
            const auto studio = StudioPaths::Folder(StudioPaths::BGM);
            Require((d.bgm.file.starts_with(folder.generic_string() + "/") ||
                     d.bgm.file.starts_with(studio.generic_string() + "/")) && path.has_filename() &&
                    path.lexically_normal().generic_string() == d.bgm.file &&
                    d.bgm.file.find('\\') == std::string::npos, "bgm.file");
        }
        if (b.contains("volume"))
        {
            d.bgm.volume = Number(b.at("volume"));
        }
        Require(d.bgm.volume <= 1, "bgm.volume");
        if (b.contains("fadeInSec"))
        {
            d.bgm.fadeInSec = Number(b.at("fadeInSec"));
        }
    }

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
    if (root.contains("sky"))
    {
        const auto& settings = root.at("sky");
        const auto name = settings.at("type").get<std::string>();
        auto mode = std::find(std::begin(SkyNames), std::end(SkyNames), name);
        Require(mode != std::end(SkyNames), "sky.type");
        d.sky = static_cast<SkyType>(mode - std::begin(SkyNames));
        auto read = [&](const char* key, float& value, float minimum, float maximum) {
            if (settings.contains(key))
            {
                value = Number(settings.at(key), minimum);
            }
            Require(value <= maximum, key);
        };
        read("starDensity", d.space.starDensity, 0, 1);
        read("starBrightness", d.space.starBrightness, 0, 5);
        read("nebulaStrength", d.space.nebulaStrength, 0, 3);
        read("rotationSpeed", d.space.rotationSpeed, -1, 1);
    }
    else
    {
        d.sky = sky.at("dome").get<bool>() ? SkyType::Weather : SkyType::None;
    }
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
    if (root.contains("nameBoard"))
    {
        const auto& board = root.at("nameBoard");
        d.nameBoard.maxDistance = Number(board.at("maxDistance"));
        d.nameBoard.fadeDistance = Number(board.at("fadeDistance"));
    }

    const auto& fog = root.at("fog");
    d.fog.Color = ReadVector(fog.at("color"), true);
    d.fog.MinDist = Number(fog.at("near"));
    d.fog.MaxDist = Number(fog.at("far"));
    if (fog.contains("distanceScale"))
    {
        d.fogDistanceScale = Number(fog.at("distanceScale"), .1f);
        Require(d.fogDistanceScale <= 5.f, "fog.distanceScale");
    }
    if (fog.contains("weatherEnabled"))
    {
        Require(fog.at("weatherEnabled").is_boolean(), "fog.weatherEnabled");
        d.weatherFogEnabled = fog.at("weatherEnabled").get<bool>();
    }
    Require(d.fog.MaxDist > d.fog.MinDist, "fog range");

    const auto& post = root.at("postEffect");
    d.stages = {ReadStage(post.at("stage0")), ReadStage(post.at("stage1"))};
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

Json detail::EncodeEnvironment(const EnvironmentDesc& d)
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
        {"particles",d.particles},
        {"bgm", {{"mode", BGMModeNames[static_cast<int>(d.bgm.mode)]}, {"file", d.bgm.file},
                 {"volume", d.bgm.volume}, {"fadeInSec", d.bgm.fadeInSec}}},
        {"time", {{"hour", d.hour}, {"minute", d.minute}, {"running", d.running}, {"timeScale", d.timeScale}}},
        {"sky", {{"type", SkyNames[static_cast<int>(d.sky)]},
                 {"starDensity", d.space.starDensity}, {"starBrightness", d.space.starBrightness},
                 {"nebulaStrength", d.space.nebulaStrength}, {"rotationSpeed", d.space.rotationSpeed}}},
        {"weather", {{"type", WeatherNames[static_cast<int>(d.weather)]}, {"dome", d.sky == SkyType::Weather}, {"overlay", d.overlay}}},
        {"lighting", {{"ambient", vec(d.ambient)}, {"directional", {
            {"position", vec(s.Position)}, {"target", vec(s.Target)}, {"diffuse", vec(s.DiffuseColor)},
            {"specular", vec(s.SpecColor)}, {"intensity", d.intensity}}}}},
        {"nameBoard", {{"maxDistance", d.nameBoard.maxDistance}, {"fadeDistance", d.nameBoard.fadeDistance}}},
        {"fog", {{"color", vec(d.fog.Color)}, {"near", d.fog.MinDist}, {"far", d.fog.MaxDist},
                 {"distanceScale", d.fogDistanceScale}, {"weatherEnabled", d.weatherFogEnabled}}},
        {"postEffect", {{"stage0", WriteStage(d.stages[0])}, {"stage1", WriteStage(d.stages[1])}}},
        {"pointLights", lights}
    };
}

float EnvironmentDesc::FogFar(WeatherType type) const
{
    const float far = fogDistanceScale * FogFactor(type) * fog.MaxDist;
    // 終了距離が開始距離を下回っても、シェーダーに逆転した範囲を渡さない。
    if (far <= fog.MinDist)
        return std::max(fog.MinDist + .001f, std::nextafter(fog.MinDist, fog.MaxDist));
    return std::min(far, std::numeric_limits<float>::max());
}

WeatherType SceneEnvironment::CurrentWeather() const
{
    return mWeather.GetWeatherType();
}

namespace {
void ApplyLighting(LightingManager& lm, const EnvironmentDesc& d)
{
    lm.SetAmbientColor(d.ambient);
    lm.SetDirectionalLight(d.sun);
    lm.SetSunIntensity(d.intensity);
    FogInfo fog = d.fog;
    fog.MaxDist = d.FogFar(d.weather);
    lm.SetFogInfo(fog);
}
} // namespace

SceneEnvironment::SceneEnvironment(Application& app, WeatherManager& weather, std::string path,
                                   const std::string& sceneID)
    : mApp(app), mWeather(weather), mSceneID(SceneDirectory(sceneID).empty() ? "" : sceneID),
      mDefaultPath(path), mPath(std::move(path))
{
    mPreviousPost = app.GetRenderer()->GetPostEffect();
    auto lm = app.GetRenderer()->GetLightingManager();
    mPrevious.sun = lm->GetDirectionalLight();
    mPrevious.intensity = lm->GetSunIntensity();
    mPrevious.ambient = lm->GetAmbientColor();
    mPrevious.fog = lm->GetFogInfo();
    mPrevious.running = app.GetTimeOfDaySystem()->IsRunning();
    mPrevious.timeScale = app.GetTimeOfDaySystem()->GetTimeScale();
    if (mPath.empty())
    {
        // 初回表示では Apply せず、現在の空や時計、画面効果をそのまま保つ。
        mSettings = mPrevious;
        mSettings.hour = app.GetTimeOfDaySystem()->GetHour();
        mSettings.minute = app.GetTimeOfDaySystem()->GetMinute();
        mSettings.weather = weather.GetWeatherType();
        mSettings.sky = weather.IsDomeVisible() ? SkyType::Weather : SkyType::None;
        mSettings.overlay = weather.IsOverlayVisible();
        mSettings.stages[0].effect = mPreviousPost.stage0;
        mSettings.stages[1].effect = mPreviousPost.stage1;
        mSaved = mSettings;
        mInitial = mSettings;
    }
}

SceneEnvironment::~SceneEnvironment()
{
    // 通常曲は次のシーンが継続する場合がある。試聴と一時演出だけを終了する。
    mApp.GetSoundMixer()->StopBGMPreview();
    mApp.GetSoundMixer()->ClearBGMOverride();
    mApp.GetRenderer()->SetPostEffect(mPreviousPost);
    ApplyLighting(*mApp.GetRenderer()->GetLightingManager(), mPrevious);
    mApp.GetTimeOfDaySystem()->SetRunning(mPrevious.running);
    mApp.GetTimeOfDaySystem()->SetTimeScale(mPrevious.timeScale);
}

// 時刻や天候のプレビューでは曲を再適用しない。
void SceneEnvironment::ApplyBGM()
{
    auto& mixer = *mApp.GetSoundMixer();
    mixer.StopBGMPreview();
    const auto& bgm = mSettings.bgm;
    switch (bgm.mode)
    {
    case BGMMode::Continue:
        break;
    case BGMMode::Stop:
        mixer.StopSceneBGM();
        break;
    case BGMMode::Play:
        if (!mixer.PlaySceneBGM(bgm.file, bgm.volume, bgm.fadeInSec))
        {
            mixer.StopSceneBGM();
            SDL_Log("BGM unavailable: %s", bgm.file.c_str());
        }
        break;
    }
}

void SceneEnvironment::Apply(bool setClock)
{
    const auto& d = mSettings;
    auto* clock = mApp.GetTimeOfDaySystem();
    if (setClock)
    {
        clock->SetTime(d.hour, d.minute);
    }
    clock->SetTimeScale(d.timeScale);
    clock->SetRunning(d.running);
    ApplyLighting(*mApp.GetRenderer()->GetLightingManager(), d);
    const bool space = d.sky == SkyType::Space;
    mWeather.SetLayers(d.sky == SkyType::Weather, !space && d.overlay);
    if (space && !mSpaceActor)
    {
        mSpaceActor = std::make_unique<Actor>(&mApp);
        mSpaceActor->CreateComponent<SpaceDomeComponent>();
    }
    if (mSpaceActor)
    {
        auto* dome = mSpaceActor->GetComponent<SpaceDomeComponent>();
        dome->SetVisible(space);
        dome->SetSettings(d.space);
    }
    mWeather.ChangeWeather(d.weather);
    mAppliedWeather = d.weather;
}

void SceneEnvironment::SetPostEffectOverride(std::optional<PostEffectDesc> effect)
{
    mPostOverride = effect;
    Update(0);
}

void SceneEnvironment::RestartStage(size_t index, bool play)
{
    mPlayback.at(index) = {0, play};
    Update(0);
}

void SceneEnvironment::RestartParticles()
{
    if (!mParticles.empty())
    {
        mApp.GetRenderer()->WaitIdle();
    }
    mParticles.resize(mSettings.particles.size());
    for (size_t i = 0; i < mParticles.size(); ++i)
    {
        const auto& ref = mSettings.particles[i];
        auto& actor = mParticles[i];
        if (!actor)
        {
            actor = std::make_unique<Actor>(&mApp);
        }
        actor->SetPosition(ref.followCamera ? mApp.GetRenderer()->GetInvViewMatrix().GetTranslation() : Vector3::Zero);
        auto* reuse = actor->GetComponent<ParticleComponent>();
        if (!LoadParticle(mApp, ref.type).Attach(*actor, ref, reuse) && reuse)
        {
            actor->RemoveComponent(reuse);
        }
    }
}

void SceneEnvironment::UpdateParticles(float deltaTime, const std::string& type)
{
    for (size_t i = 0; i < mParticles.size() && i < mSettings.particles.size(); ++i)
    {
        if (!type.empty() && mSettings.particles[i].type != type) continue;
        if (mSettings.particles[i].followCamera)
        {
            mParticles[i]->SetPosition(mApp.GetRenderer()->GetInvViewMatrix().GetTranslation());
        }
        if (deltaTime > 0)
        {
            mParticles[i]->Update(deltaTime);
        }
    }
}

void SceneEnvironment::Update(float deltaTime)
{
    // ゲーム側の ChangeWeather も反映する。空が決めた霧色は維持する。
    if (mAppliedWeather != CurrentWeather())
    {
        mAppliedWeather = CurrentWeather();
        if (mSettings.sky == SkyType::Weather && mSettings.weatherFogEnabled)
            mApp.GetRenderer()->GetLightingManager()->SetFogMaxDist(mSettings.FogFar(mAppliedWeather));
    }
    if (mSpaceActor && mSettings.sky == SkyType::Space && deltaTime > 0)
    {
        mSpaceActor->Update(deltaTime);
    }
    UpdateParticles(deltaTime);
    auto sample = [&](size_t index) {
        const auto& stage = mSettings.stages[index];
        auto result = stage.effect;
        if (!stage.animate || result.type == PostEffectType::None)
        {
            return result;
        }

        auto& state = mPlayback[index];
        if (state.playing)
        {
            state.elapsed += deltaTime;
        }
        const double duration = stage.duration;
        if (stage.loop)
        {
            // 往復時も duration は片道の秒数。フレームをまたいだ余りを保持する。
            state.elapsed = std::fmod(state.elapsed, stage.pingPong ? 2 * duration : duration);
        }
        else if (state.elapsed >= duration)
        {
            state.elapsed = duration;
            state.playing = false;
        }
        double t = state.elapsed / duration;
        if (t > 1)
        {
            t = 2 - t;
        }
        result.intensity = std::lerp(stage.start, stage.end, static_cast<float>(t));
        return result;
    };
    // 一時効果の表示中も、通常のアニメーションの再生位置を進める。
    const PostEffectDesc current{sample(0), sample(1)};
    mApp.GetRenderer()->SetPostEffect(mPostOverride.value_or(current));
}

std::vector<std::string> SceneEnvironment::Presets() const
{
    return ListPresets(StudioPaths::Base(*mApp.GetAssetManager()).string(), mSceneID);
}

std::vector<std::string> SceneEnvironment::ListPresets(const std::string& assets, const std::string& sceneID)
{
    namespace fs = std::filesystem;
    const auto directory = SceneDirectory(sceneID, assets);
    if (directory.empty() || assets.empty()) return {};
    std::vector<std::string> ids{"Default"};
    const auto dir = StudioPaths(assets).Resolve(directory) / "Environments";
    std::error_code ec;
    if (fs::is_symlink(dir, ec)) return ids;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
    {
        const auto& file = it->path();
        if (file.extension() != ".json" || it->is_symlink(ec) || !it->is_regular_file(ec)) continue;
        auto id = file.stem().string();
        if (id != "Default" && StudioPaths::ValidId(id)) ids.push_back(std::move(id));
    }
    std::sort(ids.begin() + 1, ids.end());
    return ids;
}

bool SceneEnvironment::CreatePreset(const std::string& id)
{
    if (!SupportsPresets() || id == "Default" || !StudioPaths::ValidId(id)) return false;
    const auto dir = SceneDirectory(mSceneID, StudioPaths::Base(*mApp.GetAssetManager()).string());
    if (!SaveAs(dir + "Environments/" + id + ".json")) return false;
    mPresetID = id;
    return true;
}

bool SceneEnvironment::SwitchPreset(const std::string& id)
{
    if (!SupportsPresets()) return false;
    if (id == mPresetID) return true;
    if (id == "Default")
    {
        if (mDefaultPath.empty())
        {
            // Environment.json がないシーンでも、編集開始時の状態へ戻せる。
            mPath.clear();
            mSource.clear();
            mSaved = *mInitial;
            Reset();
        }
        else if (!LoadFile(mDefaultPath)) return false;
    }
    else
    {
        const auto ids = Presets();
        if (std::find(ids.begin(), ids.end(), id) == ids.end()) return false;
        const auto assets = StudioPaths::Base(*mApp.GetAssetManager()).string();
        const auto path = mApp.GetAssetManager()->ResolvePath(SceneDirectory(mSceneID, assets)) / "Environments" / (id + ".json");
        if (!LoadFile(path.string())) return false;
    }
    mPresetID = id;
    return true;
}

bool SceneEnvironment::HasUnsavedChanges()
{
    SyncLights();
    return detail::EncodeEnvironment(mSettings) != detail::EncodeEnvironment(mSaved);
}

bool SceneEnvironment::Reload()
{
    return LoadFile(mPath);
}

bool SceneEnvironment::LoadFile(const std::string& path)
{
    // 全項目の検証が済むまではプレビュー中の環境に触れない。
    try
    {
        std::ifstream in(path);
        if (!in)
        {
            return false;
        }
        const auto root = Json::parse(in);
        auto settings = detail::DecodeEnvironment(root);
        mSource = root.dump();
        mSaved = std::move(settings);
        mPath = path;
    }
    catch (const std::exception& e)
    {
        SDL_Log("Environment %s: %s", path.c_str(), e.what());
        return false;
    }
    Reset();
    return true;
}

void SceneEnvironment::Reset()
{
    mApp.GetSoundMixer()->ClearBGMOverride();
    mPostOverride.reset();
    mLights.clear();
    mSettings = mSaved;
    RestartParticles();
    mSettings.pointLights.clear();
    for (const auto& l : mSaved.pointLights)
    {
        AddLight(l);
    }
    Apply(true);
    ApplyBGM();
    mPlayback = {};
    Update(0);
}

bool SceneEnvironment::SaveAs(const std::string& relativePath, bool useAsCurrent)
{
    namespace fs = std::filesystem;
    try
    {
        fs::path file(relativePath);
        if (file.empty() || file.has_root_path() || !file.has_filename())
        {
            return false;
        }
        if (!file.has_extension())
        {
            file += ".json";
        }
        if (file.extension() != ".json")
        {
            return false;
        }
        const fs::path assets(StudioPaths::Base(*mApp.GetAssetManager()));
        if (assets.empty())
        {
            return false;
        }
        auto path = *file.begin() == StudioPaths::Root
            ? assets : fs::path(mApp.GetAssetManager()->GetAssetsPath());
        const auto physical = mApp.GetAssetManager()->ResolvePath(file).lexically_relative(path);
        if (physical.empty()) return false;
        for (const auto& part : physical)
        {
            if (part == ".." || part == ".")
            {
                return false;
            }
            path /= part;
            if (fs::is_symlink(path))
            {
                return false;
            }
        }

        SyncLights();
        const auto root = detail::EncodeEnvironment(mSettings);
        detail::DecodeEnvironment(root);
        if (!JsonHelper::CreateNewFile(path, root))
        {
            return false;
        }
        if (!useAsCurrent)
        {
            return true;
        }
        mPath = path.string();
        if (file == SceneDirectory(mSceneID, assets.string()) + "Environment.json")
        {
            mDefaultPath = mPath;
            mInitial.reset();
            mPresetID = "Default";
        }
        mSaved = mSettings;
        mSource = root.dump();
        ApplyBGM();
        return true;
    }
    catch (const std::exception& e)
    {
        SDL_Log("Environment Save As: %s", e.what());
        return false;
    }
}

bool SceneEnvironment::Save()
{
    SyncLights();
    try
    {
        std::ifstream in(mPath);
        if (!in)
        {
            return false;
        }
        auto root = Json::parse(in);
        in.close();
        // 読み込み後に外部で変更された設定を上書きしない。空白や改行の違いは比較から除く。
        if (root.dump() != mSource)
        {
            return false;
        }
        // 固定とアニメーションを切り替えたときに古いキーを残さない。
        root.erase("postEffect");
        root.merge_patch(detail::EncodeEnvironment(mSettings));
        detail::DecodeEnvironment(root);
        if (!JsonHelper::ReplaceWithBackup(mPath, root))
        {
            return false;
        }
        mSaved = mSettings;
        mSource = root.dump();
        ApplyBGM();
        return true;
    }
    catch (const std::exception& e)
    {
        SDL_Log("Environment %s: %s", mPath.c_str(), e.what());
    }
    return false;
}

bool SceneEnvironment::AddLight(const EnvironmentLight& light)
{
    if (mLights.size() >= kMaxScenePointLights)
    {
        return false;
    }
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
    if (index >= mLights.size())
    {
        return;
    }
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

} // namespace toy::kit
