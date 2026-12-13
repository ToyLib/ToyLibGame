#pragma once

#include "CharacterFile.h"
#include <optional>
#include "NPC.h"
#include "Skirmisher.h"

namespace toy::kit::character {

// Assets からの相対パスで1件読み込む。検証に失敗した場合はログを出して nullopt を返す。
std::optional<Character> LoadCharacter(toy::Application& app, const CharacterProject& project,
                                       const std::filesystem::path& relativePath);

std::unique_ptr<Skirmisher> CreateEnemy(const Character& c, toy::Application* app,
                                        const Vector3& pos, toy::kit::Prefab* target);
std::unique_ptr<NPC> CreateNPC(const Character& c, toy::Application* app,
                               const Vector3& pos, toy::kit::Prefab* target);

} // namespace toy::kit::character
