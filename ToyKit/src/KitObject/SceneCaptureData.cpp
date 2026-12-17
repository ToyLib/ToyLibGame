#include "KitObject/SceneCaptureData.h"
#include "KitStudio/StudioPaths.h"
#include "Engine/Core/Actor.h"
#include "Utils/JsonHelper.h"
#include <fstream>

namespace toy::kit {
namespace {
using Json = nlohmann::json;
constexpr std::array modes{"Fixed", "Mirror", "Water"};
constexpr std::array materials{"Plain", "Monitor", "Mirror", "Water"};

int Index(const auto& names, const Json& value)
{
    auto it = std::find(names.begin(), names.end(), value.get<std::string>());
    if (it == names.end()) throw std::invalid_argument("Unknown capture or surface mode");
    return int(it - names.begin());
}

SceneCaptureData Decode(const Json& j)
{
    SceneCaptureData d;
    d.id = j.at("id");
    if (j.at("format") != "ToyKit.SceneCapture.1" || !StudioPaths::ValidId(d.id))
        throw std::invalid_argument("Invalid SceneCapture format or ID");
    auto& c = j.at("capture");
    d.mode = CaptureMode(Index(modes, c.at("mode")));
    auto pixels = [](const Json& value) {
        if (!value.is_number_integer() || value.get<double>() < 1 || value.get<double>() > 4096)
            throw std::invalid_argument("Capture dimension must be an integer from 1 to 4096");
        return value.get<int>();
    };
    d.camera.width = pixels(c.at("width"));
    d.camera.height = pixels(c.at("height"));
    d.camera.fov = c.at("fov");
    d.camera.updateHz = c.at("updateHz");
    d.area.scWidth = c.at("surfaceWidth");
    d.area.scHeight = c.at("surfaceHeight");
    auto& s = j.at("surface");
    d.surface = s.at("enabled");
    d.material = SurfaceMode(Index(materials, s.at("mode")));
    d.width = s.at("width");
    d.height = s.at("height");
    d.opacity = s.at("opacity");
    d.flipX = s.at("flipX");
    d.flipY = s.at("flipY");
    auto valid = [](float x, float lo, float hi) { return x >= lo && x <= hi; };
    if (!valid(d.camera.fov, 1, 179) || !valid(d.camera.updateHz, 0, 240) ||
        !valid(d.area.scWidth, .01f, 10000) || !valid(d.area.scHeight, .01f, 10000) ||
        !valid(d.width, .01f, 10000) || !valid(d.height, .01f, 10000) || !valid(d.opacity, 0, 1))
        throw std::invalid_argument("Capture settings out of range");
    return d;
}
}

std::string CaptureJson(const SceneCaptureData& d)
{
    Json j = {{"format","ToyKit.SceneCapture.1"}, {"id",d.id},
        {"capture", {{"mode",modes.at(int(d.mode))}, {"width",d.camera.width}, {"height",d.camera.height},
            {"updateHz",d.camera.updateHz}, {"fov",d.camera.fov},
            {"surfaceWidth",d.area.scWidth}, {"surfaceHeight",d.area.scHeight}}},
        {"surface", {{"enabled",d.surface}, {"mode",materials.at(int(d.material))},
            {"width",d.width}, {"height",d.height}, {"opacity",d.opacity},
            {"flipX",d.flipX}, {"flipY",d.flipY}}}};
    return j.dump(2);
}

SceneCaptureData ReadCapture(const std::filesystem::path& file)
{
    std::ifstream stream(file);
    auto d = Decode(Json::parse(stream));
    if (file.stem() != d.id) throw std::invalid_argument("Capture ID must match filename");
    return d;
}

void SaveCapture(const std::filesystem::path& file, const SceneCaptureData& data, const std::string& original)
{
    auto j = Json::parse(CaptureJson(data));
    if (Decode(j).id != file.stem()) throw std::invalid_argument("Capture ID must match filename");
    if (original.empty())
    {
        if (!JsonHelper::CreateNewFile(file, j)) throw std::runtime_error("Cannot create capture. Check ID.");
        return;
    }
    if (CaptureJson(ReadCapture(file)) != original) throw std::runtime_error("File changed. Reload or Save As.");
    if (!JsonHelper::ReplaceWithBackup(file, j)) throw std::runtime_error("Backup or save failed");
}

SceneCaptureComponent* AttachCapture(Actor& actor, const SceneCaptureData& d)
{
    auto* capture = actor.CreateComponent<SceneCaptureComponent>();
    capture->Init(d.camera);
    capture->SetCaptureMode(d.mode);
    capture->SetSurfaceInfo(d.area);
    if (d.surface)
    {
        auto* plane = actor.CreateComponent<RenderSurfaceComponent>();
        plane->SetTexture(capture->GetColorTexture());
        plane->SetScale(d.width, d.height);
        plane->SetFlip(d.flipX, d.flipY);
        plane->SetSurfaceMode(d.material);
        plane->SetOpacity(d.opacity);
    }
    return capture;
}
} // namespace toy::kit
