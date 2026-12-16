#pragma once

#include "KitScene/IScene.h"
#include "ToyLib.h"

namespace onitaiji {

class TitleScene : public toy::kit::IScene
{
public:
    static constexpr auto SceneID = "Title";
    const char* GetSceneID() const override { return SceneID; }

    void ProcessInput(const struct toy::InputState& input) override;

    // タイトル / ストーリー中はポーズメニューを開かない
    bool AllowsPause() const override { return false; }
protected:
    void DefineWorld() override;
private:
    toy::ChoiceListActor* mMenu = nullptr;
};

} // namespace onitaiji
