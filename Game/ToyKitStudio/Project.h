#pragma once

#include "KitCharacter/CharacterFile.h"

namespace studio {
// Studioは1回の起動につき1つのアセットルートを使う。接続先はゲーム側で指定する。
const toy::kit::character::CharacterProject& Project();
}
