#pragma once

#include "KitCore/IScene.h"
#include "ToyLib.h"
#include <iostream>
#include <memory>

namespace onitaiji {

class StoryScene : public toy::kit::IScene
{
public:
    const char* GetSceneID() const override { return "Story"; }

    // タイトル / ストーリー中はポーズメニューを開かない
    bool AllowsPause() const override { return false; }
protected:
    void DefineWorld() override;

private:
    class toy::MessageBoxActor* mMsgActor;
    std::string mStory;
    void OpenStory();
};

} // namespace onitaiji
