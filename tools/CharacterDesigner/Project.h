#pragma once

#include "KitCharacter/CharacterFile.h"
#include "KitPrefab/HumanoidDesc.h"

#include <vector>

namespace character_designer {
using toy::kit::character::Character;
using toy::kit::character::Collider;
using toy::kit::character::ValidId;

// Character Designerで1つのゲームを編集するための設定。ゲームの Assets/studio.json から読み込み、ゲームのコードは参照しない。
struct Project
{
    std::string name;
    std::string assets;
    std::string initialModel;
    std::string panelFont;
    // 編集できるモデルと、選んだ直後の値。
    toy::kit::character::CharacterPresets presets;
    // 番号ではなくクリップ名で指定したモーション。モデル → アクション → クリップ名。
    std::map<std::string, std::map<std::string, std::string>> motionNames;
    // AIテストで追いかけられる側。待機は番号かクリップ名で指定する。
    toy::kit::HumanoidDesc target;
    int targetIdle = 0;
    std::string targetIdleName;
    // 読み込みに失敗した理由。
    std::string error;
};

// Game/*/Assets/studio.json を名前順に返す。
std::vector<std::filesystem::path> FindProjects();

// Character Designerは1回の起動につき1つのアセットルートを使う。開くのは起動時の1回だけ。
// 読み込みに失敗した場合は error を持つ空の設定になる。
void OpenProject(const std::filesystem::path& file);
const Project& CurrentProject();

// 大文字小文字を区別せず、"Armature|" のような接頭辞は省いて指定できる。無ければ -1。
int FindClip(const std::vector<std::string>& clips, const std::string& name);
}
