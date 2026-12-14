#pragma once

#include "Engine/Core/Application.h"
#include <filesystem>
#include <memory>

namespace character_designer {

class CharacterDesigner final : public toy::Application
{
public:
    CharacterDesigner();
    ~CharacterDesigner() override;

private:
    const char* GetGameWindowTitle() const override { return "ToyKit Character Designer"; }
    void InitGame() override;
    void UpdateGame(float deltaTime) override;
    void ShutdownGame() override;

    void Open(const std::filesystem::path& directory);

    struct Workspace;
    std::unique_ptr<Workspace> mWorkspace;
    // プロジェクトが複数または未検出の場合の選択画面。
    struct Chooser;
    std::unique_ptr<Chooser> mChooser;
};

} // namespace character_designer

namespace game_entry::CharacterDesigner {
using Application = character_designer::CharacterDesigner;
inline constexpr char DisplayName[] = "Character Designer";
}
