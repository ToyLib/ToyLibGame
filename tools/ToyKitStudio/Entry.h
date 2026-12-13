#pragma once

#include "Engine/Core/Application.h"
#include <filesystem>
#include <memory>

namespace studio {

class Studio final : public toy::Application
{
public:
    Studio();
    ~Studio() override;

private:
    const char* GetGameWindowTitle() const override { return "ToyKit Studio"; }
    void InitGame() override;
    void UpdateGame(float deltaTime) override;
    void ShutdownGame() override;

    void Open(const std::filesystem::path& projectFile);

    struct Workspace;
    std::unique_ptr<Workspace> mWorkspace;
    // プロジェクトが複数ある場合の選択画面。
    struct Chooser;
    std::unique_ptr<Chooser> mChooser;
};

} // namespace studio

namespace game_entry::ToyKitStudio {
using Application = studio::Studio;
inline constexpr char DisplayName[] = "ToyKit Studio";
}
