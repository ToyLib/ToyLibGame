#include "KitScene/IScene.h"
#include "KitStudio/StudioPaths.h"
#include "KitEditor/Environment/LightingEditor.h"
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

void IScene::ReleaseEnvironment()
{
    if (!mEnvironment)
    {
        return;
    }
    if (mApp->GetNameBoardDistance() == &mEnvironment->Settings().nameBoard)
    {
        mApp->SetNameBoardDistance(nullptr);
        if (mLightingEditor)
        {
            mApp->SetEditorShortcut({});
        }
    }
    if (mLightingEditor)
    {
        mLightingEditor->SetEnabled(false);
    }
    mLightingEditor.reset();
    mEnvironment.reset();
}

void IScene::BindEnvironment()
{
    mApp->SetNameBoardDistance(&mEnvironment->Settings().nameBoard);
    if (!mApp->IsDeveloperMode() || !StudioPaths::IsManaged(*mApp->GetAssetManager()))
    {
        return;
    }
    mLightingEditor = std::make_unique<LightingEditor>(*mApp);
    mLightingEditor->SetEnvironment(mEnvironment.get());
    mApp->SetEditorShortcut([this] {
        mLightingEditor->SetEnabled(!mLightingEditor->IsEnabled());
    });
}

bool IScene::LoadEnvironment(const std::string& file)
{
    const auto path = (mApp->GetAssetManager()->ResolvePath(file)).string();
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
        SDL_Log("Failed to load environment %s", env->Path().c_str());
        return false;
    }
    mEnvironment = std::move(env);
    BindEnvironment();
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
    BindEnvironment();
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
