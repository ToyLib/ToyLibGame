#pragma once

#include "FieldSceneBase.h"

namespace onitaiji {

class SnowScene : public FieldSceneBase
{
public:
    static constexpr auto SceneID = "Snow";
    const char* GetSceneID() const override { return SceneID; }
    void Update(float deltaTime) override;
    std::vector<toy::kit::PauseMenuItem> GetPauseMenuItems() override;

protected:
    void DefineWorld() override;
    void OnLayoutLoaded() override;

private:
    toy::Actor* mPlayerCamera = nullptr;
};

} // namespace onitaiji
