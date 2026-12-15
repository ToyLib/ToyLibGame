#pragma once

#include "KitCore/SceneEnvironment.h"
#include "Utils/JsonHelper.h"

namespace toy::kit::detail {

EnvironmentDesc DecodeEnvironment(const nlohmann::json& root);
nlohmann::json EncodeEnvironment(const EnvironmentDesc& settings);

} // namespace toy::kit::detail
