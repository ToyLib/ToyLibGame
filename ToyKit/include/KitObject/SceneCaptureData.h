#pragma once

#include "Graphics/Effect/SceneCaptureComponent.h"
#include "Graphics/Effect/RenderSurfaceComponent.h"
#include <filesystem>

namespace toy::kit {

struct SceneCaptureData
{
    std::string id = "NewCapture";
    CaptureMode mode = CaptureMode::Mirror;
    SceneCaptureComponent::Desc camera{.updateHz = 30};
    SurfaceInfo area{10, 10};
    bool surface = true;
    SurfaceMode material = SurfaceMode::Mirror;
    float width = 10, height = 10, opacity = 1;
    bool flipX = true, flipY = false;
};

std::string CaptureJson(const SceneCaptureData& data);
SceneCaptureData ReadCapture(const std::filesystem::path& file);
void SaveCapture(const std::filesystem::path& file, const SceneCaptureData& data,
                 const std::string& original = {});
SceneCaptureComponent* AttachCapture(Actor& actor, const SceneCaptureData& data);

} // namespace toy::kit
