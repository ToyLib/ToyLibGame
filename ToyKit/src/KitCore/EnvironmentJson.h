#pragma once

#include "KitCore/SceneEnvironment.h"
#include "Utils/JsonHelper.h"

namespace toy::kit::detail {

// 読み込み時と保存前の検証で同じ変換処理を使い、環境設定の受け入れ条件を揃える。
EnvironmentDesc DecodeEnvironment(const nlohmann::json& root);
nlohmann::json EncodeEnvironment(const EnvironmentDesc& settings);

} // namespace toy::kit::detail
