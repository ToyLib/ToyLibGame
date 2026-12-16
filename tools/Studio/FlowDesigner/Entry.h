#pragma once

#include "Engine/Core/Application.h"
#include <memory>

namespace flow_designer {
class FlowDesigner final : public toy::Application
{
public:
    FlowDesigner();
    ~FlowDesigner() override;

private:
    const char* GetGameWindowTitle() const override { return "ToyKit Flow Designer"; }
    bool UsesEnvironmentShortcut() const override { return false; }
    void InitGame() override;
    void UpdateGame(float) override;
    void ShutdownGame() override;
    struct Workspace;
    std::unique_ptr<Workspace> mWorkspace;
};
}

namespace game_entry::FlowDesigner {
using Application = flow_designer::FlowDesigner;
inline constexpr int ListPriority = 50;
inline constexpr char DisplayName[] = "Game Flow Designer";
}
