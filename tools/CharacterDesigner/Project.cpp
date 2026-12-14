#include "Project.h"
#include "Utils/JsonHelper.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>

namespace character_designer {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;

Project current;
} // namespace

std::string Utf8(const fs::path& path)
{
    const auto text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

std::vector<fs::path> FindProjects()
{
#ifdef TOYLIB_SOURCE_DIR
    const std::string base = TOYLIB_SOURCE_DIR;
    fs::path root = fs::path(std::u8string(base.begin(), base.end())) / "Game";
#else
    fs::path root = fs::path(__FILE__).parent_path().parent_path().parent_path() / "Game";
#endif
    std::error_code ec;
    if (!fs::is_directory(root, ec)) root = "Game";
    std::vector<fs::path> found;
    for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
    {
        const auto dir = it->path() / "Assets" / "Characters";
        std::error_code missing;
        if (fs::is_directory(dir, missing)) found.push_back(dir);
    }
    std::sort(found.begin(), found.end());
    return found;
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

void OpenProject(const fs::path& directory)
{
    current = {};
    current.directory = directory;
    const auto root = directory.parent_path();
    current.name = Utf8(root.parent_path().filename());
    current.assets = Utf8(root) + "/";
}

const Project& CurrentProject() { return current; }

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
