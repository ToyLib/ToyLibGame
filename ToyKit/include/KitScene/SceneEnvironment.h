#pragma once
#include "Graphics/Billboard/NameBoardDistance.h"
#include "KitParticle/ParticleDefinition.h"

#include "Environment/WeatherTypes.h"
#include "Environment/SpaceDomeComponent.h"
#include "Render/LightingManager.h"
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace toy {

class Actor;
class Application;
class WeatherManager;
}

namespace toy::kit {

// シーンに保存する点光源 1 灯分の設定。光源の値を残したまま enabled で点灯を切り替える。
struct EnvironmentLight
{
    std::string name    { "Point light" };
    bool enabled        { true };
    PointLightData data { Vector3::Zero, Vector3(1, 1, 1), 3, 1, 0.09f, 0.032f, 28 };
};

enum class BGMMode { Play, Stop, Continue };
inline constexpr const char* BGMModeNames[] = {"Play", "Stop", "Continue"};

struct EnvironmentBGM
{
    BGMMode mode { BGMMode::Continue };
    std::string file;
    float volume    { 1 };
    float fadeInSec { 0 };
};

enum class SkyType { None, Weather, Space };
inline constexpr const char* SkyNames[] = {"None", "Weather", "Space"};

struct EnvironmentDesc
{
    EnvironmentBGM bgm;
    std::vector<ParticleRef> particles;
    int hour            { 12 };
    int minute          { 0 };
    float timeScale     { 60 };
    bool running        { true };
    WeatherType weather { WeatherType::CLEAR };
    SkyType sky         { SkyType::Weather };
    SpaceDomeSettings space;
    bool overlay { true };
    // 自動制御中も手動設定は変更せず、Weather を外したときに復元する。
    DirectionalLight sun;
    float intensity { 1 };
    Vector3 ambient { 0.5f, 0.5f, 0.5f };
    FogInfo fog; // 保存する基準距離。倍率は描画に渡すときだけ適用する。
    float fogDistanceScale { 1.f };
    bool weatherFogEnabled { false };
    float FogFactor(WeatherType type) const
    {
        return sky == SkyType::Weather && weatherFogEnabled ? WeatherFogFactor(type) : 1.f;
    }
    float FogFar(WeatherType type) const;
    NameBoardDistance nameBoard;
    std::vector<EnvironmentLight> pointLights;
};

inline constexpr const char* WeatherNames[] = {"SIMPLE", "CLEAR", "CLOUDY", "RAIN", "STORM", "SNOW"};

//=============================================================================
// SceneEnvironment
//  シーンの照明、空、天候、BGMを管理する。
//  保存する光源はシーンに固定したものに限り、移動するエフェクトの光源は含めない。
//=============================================================================
class SceneEnvironment
{
public:
    SceneEnvironment(Application& app, WeatherManager& weather, std::string path, const std::string& sceneID = {});
    ~SceneEnvironment();
    // Default は既存の Environment.json。追加分は同じシーンの Environments/ に保存する。
    bool SupportsPresets() const { return !mSceneID.empty(); }
    const std::string& PresetID() const { return mPresetID; }
    std::vector<std::string> Presets() const;
    static std::vector<std::string> ListPresets(const std::string& assets, const std::string& sceneID);
    bool CreatePreset(const std::string& id);
    bool SwitchPreset(const std::string& id);
    bool HasUnsavedChanges();
    bool Reload();
    bool Save();
    // Assets からの相対パス。既存のファイルは上書きしない。
    bool SaveAs(const std::string& relativePath, bool useAsCurrent = true);
    void Reset();
    WeatherType CurrentWeather() const;
    void Apply(bool setClock);
    void ApplyBGM();
    void RestartParticles();
    void UpdateParticles(float deltaTime, const std::string& type = {});
    void Update(float deltaTime);
    const EnvironmentDesc& Settings() const { return mSettings; }
    EnvironmentDesc& Settings() { return mSettings; }
    const std::string& Path() const { return mPath; }
    bool AddLight(const EnvironmentLight& light);
    void RemoveLight(size_t index);
    PointLightComponent* Light(size_t index) const;
    bool Owns(const PointLightComponent* light) const;
    void SyncLights();

private:
    Application& mApp;
    WeatherType mAppliedWeather { WeatherType::CLEAR };
    WeatherManager& mWeather;
    std::unique_ptr<Actor> mSpaceActor;
    bool LoadFile(const std::string& path);
    std::string mSceneID;
    std::string mDefaultPath;
    std::optional<EnvironmentDesc> mInitial;
    std::string mPresetID = "Default";
    std::string mPath;
    std::string mSource;
    EnvironmentDesc mSettings;
    EnvironmentDesc mSaved;
    EnvironmentDesc mPrevious;
    std::vector<std::unique_ptr<Actor>> mLights, mParticles;
};

} // namespace toy::kit
