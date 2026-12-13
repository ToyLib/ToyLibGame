#pragma once

#include "KitCharacter/CharacterFile.h"

namespace onitaiji {
inline constexpr const char* AssetsPath = "Game/OniTaiji/Assets/";

// モデルに合わせた初期値。コードでキャラクターを作るときと、JSONを読めないときに使う。
// HPや性格などキャラクターごとの値は、Characters/*.json か生成関数に書く。
toy::kit::character::Character DefaultEnemy(const std::string& model);
toy::kit::character::Character DefaultBunny();
toy::kit::character::Character DefaultDino();
toy::kit::character::Character DefaultOrc();
toy::kit::character::Character DefaultNoriko();
}
