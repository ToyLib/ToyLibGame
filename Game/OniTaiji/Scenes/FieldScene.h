#pragma once

#include "FieldSceneBase.h"

namespace onitaiji {

class FieldScene : public FieldSceneBase
{
public:
    const char* GetSceneID() const override { return "Field"; }
    void Update(float deltaTime) override;
    std::vector<toy::kit::PauseMenuItem> GetPauseMenuItems() override;

protected:
    void DefineWorld() override;
    void OnLayoutLoaded() override;
};

} // namespace onitaiji
