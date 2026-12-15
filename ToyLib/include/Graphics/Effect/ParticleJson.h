#pragma once
#include "Graphics/Effect/ParticleDefinition.h"
#include "Utils/JsonHelper.h"

namespace toy {
void to_json(nlohmann::json& j, const ParticleRef& ref);
void from_json(const nlohmann::json& j, ParticleRef& ref);
}
