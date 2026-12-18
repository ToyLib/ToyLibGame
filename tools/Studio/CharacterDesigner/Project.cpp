#include "Project.h"
#include "Utils/StringUtil.h"
#include "Utils/JsonHelper.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>

namespace character_designer {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;

} // namespace

std::vector<CharacterEntry> ListCharacters(const fs::path& directory)
{
    std::vector<CharacterEntry> entries;
    for (const auto& item : fs::recursive_directory_iterator(directory, fs::directory_options::skip_permission_denied))
    {
        const auto& file = item.path();
        if (file.extension() != ".json" || !item.is_regular_file()) continue;
        auto label = Utf8(file.lexically_relative(directory).replace_extension());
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

// 選択した実ファイルを、キャラクター定義に保存する Studio/Models または ToyKit/Models の論理パスに戻す。
// ファイルダイアログから直接選んだ場合も、解決後の拡張子と配置先をここで検査する。
std::string ModelPath(const fs::path& game, const fs::path& file)
{
    const toy::kit::StudioPaths paths(game);
    using toy::kit::StudioPaths;
    const auto model = fs::canonical(file);
    const auto ext = StringUtil::ToLower(Utf8(model.extension()));
    if (ext != ".gltf" && ext != ".glb")
        throw std::runtime_error("glTF または GLB 形式のモデルを指定してください。");
    if (fs::is_regular_file(model))
    {
        for (const auto* mount : {StudioPaths::Root, StudioPaths::Standard})
        {
            const auto prefix = fs::path(mount) / StudioPaths::Models;
            const auto root = paths.Resolve(prefix);
            if (!fs::is_directory(root)) continue;
            const auto relative = model.lexically_relative(fs::canonical(root));
            if (!relative.empty() && *relative.begin() != "..") return Utf8(prefix / relative);
        }
    }
    throw std::runtime_error("ゲームまたは ToyKit の Models 内にあるモデルを指定してください。");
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
