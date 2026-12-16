#pragma once

#include "Engine/Core/Application.h"
#include <memory>

namespace object_designer {
class ObjectDesigner final : public toy::Application
{
public:
    ObjectDesigner();
    ~ObjectDesigner() override;

private:
    const char* GetGameWindowTitle() const override { return "ToyKit Object Designer"; }
    bool UsesEnvironmentShortcut() const override { return false; }
    void InitGame() override;
    void UpdateGame(float) override;
    void ShutdownGame() override;
    struct Workspace;
    std::unique_ptr<Workspace> mWorkspace;
};
}

namespace game_entry::ObjectDesigner {
using Application = object_designer::ObjectDesigner;
inline constexpr int ListPriority = 20;
inline constexpr char DisplayName[] = "Object Designer";
}
