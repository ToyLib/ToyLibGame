#include "Project.h"
#include "Utils/JsonHelper.h"
#include "../../ToyLib/src/Engine/Launcher/SettingsFile.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>

namespace character_designer {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;

} // namespace

std::string Utf8(const fs::path& path)
{
    const auto text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

bool Project::HasGame() const
{
    std::error_code ec;
    return game.is_absolute() && fs::is_directory(Assets(), ec);
}

bool Project::Ready() const
{
    std::error_code ec;
    return HasGame() && work.is_absolute() && fs::is_directory(work, ec);
}

static constexpr char SettingsName[] = "CharacterDesigner.json";

Project LastProject()
{
    std::ifstream input(fs::path("Game/Settings/System") / SettingsName);
    if (!input) return {};
    const auto data = Json::parse(input, nullptr, false);
    auto readPath = [&](const char* key) -> fs::path
    {
        if (!data.contains(key) || !data[key].is_string()) return {};
        const auto path = data[key].get<std::string>();
        return std::u8string(path.begin(), path.end());
    };
    Project project{readPath("lastGameDirectory"), readPath("lastWorkDirectory")};
    // 旧設定では作業先が固定だった。明示した作業先が消えた場合は再選択する。
    if (!data.contains("lastWorkDirectory") && project.HasGame())
        project.work = project.Assets() / "Characters";
    return project;
}

bool RememberProject(const Project& project)
{
    toy::launcher::SettingsFile settings{SettingsName};
    settings.data["lastGameDirectory"] = Utf8(project.game);
    settings.data["lastWorkDirectory"] = Utf8(project.work);
    return toy::launcher::SaveSettingsFile(settings);
}

std::vector<CharacterEntry> ListCharacters(const fs::path& directory)
{
    std::vector<CharacterEntry> entries;
    for (const auto& item : fs::directory_iterator(directory))
    {
        const auto& file = item.path();
        if (file.extension() != ".json" || !item.is_regular_file()) continue;
        auto label = Utf8(file.stem());
        std::ifstream input(file);
        const auto data = Json::parse(input, nullptr, false);
        if (data.is_object() && data.contains("name") && data["name"].is_string())
        {
            const auto name = data["name"].get<std::string>();
            if (!name.empty() && name != label) label += "    " + name;
        }
        entries.push_back({file, label});
    }
    std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) { return a.file < b.file; });
    return entries;
}

std::string ModelPath(const fs::path& assets, const fs::path& file)
{
    const auto relative = fs::canonical(file).lexically_relative(fs::canonical(assets));
    if (relative.empty() || *relative.begin() == ".." || !fs::is_regular_file(file))
        throw std::runtime_error("選択したゲームの Assets 内にあるモデルを指定してください。");
    return Utf8(relative);
}

int FindClip(const std::vector<std::string>& clips, const std::string& name)
{
    auto lower = [](std::string text)
    {
        for (auto& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return text;
    };
    const auto wanted = lower(name);
    for (std::size_t i = 0; i < clips.size(); ++i)
        if (lower(clips[i]) == wanted) return static_cast<int>(i);
    for (std::size_t i = 0; i < clips.size(); ++i)
        if (lower(clips[i].substr(clips[i].rfind('|') + 1)) == wanted) return static_cast<int>(i);
    return -1;
}
} // namespace character_designer
