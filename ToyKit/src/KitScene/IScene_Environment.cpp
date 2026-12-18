#include "Utils/Log.h"
#include "KitScene/IScene.h"
#include "Engine/Core/Application.h"
#include "Asset/AssetManager.h"

namespace toy::kit {

class IScene::SkyWeatherActor : public Actor
{
public:
    explicit SkyWeatherActor(Application* app, WeatherManager& weather)
        : Actor(app), mWeather(weather)
    {
        mWeather.SetWeatherDome(CreateComponent<WeatherDomeComponent>());
        mWeather.SetWeatherOverlay(CreateComponent<WeatherOverlayComponent>());
    }

    void UpdateActor(float deltaTime) override { mWeather.Update(deltaTime); }

private:
    WeatherManager& mWeather;
};

bool IScene::LoadEnvironment(const std::string& file)
{
    const auto path = (mApp->GetAssetManager()->ResolveLogicalPath(file)).string();
    if (mEnvironment)
    {
        return mEnvironment->Path() == path && mEnvironment->Reload();
    }
    auto env = std::make_unique<SceneEnvironment>(*mApp, mWeather, path, GetSceneID());
    if (!mSkyWeather.Resolve())
    {
        mSkyWeather = CreateActor<SkyWeatherActor>(mWeather)->GetHandle();
    }
    if (!env->Reload())
    {
        toy::LogError("Failed to load environment %s", env->Path().c_str());
        return false;
    }
    mEnvironment = std::move(env);
    return true;
}

SceneEnvironment& IScene::EnsureEnvironment()
{
    if (mEnvironment)
    {
        return *mEnvironment;
    }
    if (!mSkyWeather.Resolve())
    {
        mSkyWeather = CreateActor<SkyWeatherActor>(mWeather)->GetHandle();
        mWeather.SetLayers(false, false);
    }
    mEnvironment = std::make_unique<SceneEnvironment>(*mApp, mWeather, "", GetSceneID());
    return *mEnvironment;
}

void IScene::SetSkyWeather(WeatherType weather)
{
    if (!mSkyWeather.Resolve())
    {
        mSkyWeather = CreateActor<SkyWeatherActor>(mWeather)->GetHandle();
    }
    mWeather.ChangeWeather(weather);
}

} // namespace toy::kit
