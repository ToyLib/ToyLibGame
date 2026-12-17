#pragma once

#include "Engine/Core/Application.h"
#include <memory>

namespace scene_capture_editor {
class SceneCaptureEditor final : public toy::Application
{
public:
    SceneCaptureEditor();
    ~SceneCaptureEditor() override;

private:
    const char* GetGameWindowTitle() const override { return "ToyKit SceneCapture Editor"; }
    void InitGame() override;
    void UpdateGame(float) override;
    void ShutdownGame() override;
    struct Workspace;
    std::unique_ptr<Workspace> mWorkspace;
};
}

namespace game_entry::SceneCaptureEditor {
using Application = scene_capture_editor::SceneCaptureEditor;
inline constexpr int ListPriority = 25;
inline constexpr char DisplayName[] = "SceneCapture Editor";
}
