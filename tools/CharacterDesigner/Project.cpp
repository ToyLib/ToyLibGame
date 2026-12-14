#include "Project.h"
#include "Physics/ColliderFlags.h"
#include "Utils/JsonHelper.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace character_designer {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
using toy::kit::character::Character;

Project current;

// キャラクターJSONと同じキーで書いた差分を、共通の初期値に重ねる。
// モーションはクリップ名でも書けるので、名前は控えて番号に戻してから読み込む。
void AddPreset(Project& project, const std::string& model, const Json& enemy, const Json& patch)
{
    Character base;
    base.model = model;
    // "type": "npc" は戦闘の数値を持たないモデル。Character Designer が編集項目を決めるために使う。
    base.hasCombat = patch.value("type", "enemy") != "npc";
    base.id = fs::path(model).stem().string();
    base.name = base.id;
    auto data = Json::parse(toy::kit::character::CharacterJson(base));
    const auto numbers = data.at("motions");
    if (base.hasCombat) data.merge_patch(enemy);
    data.merge_patch(patch);

    auto& names = project.motionNames[model];
    names.clear();
    for (auto& [key, value] : data.at("motions").items())
    {
        if (!value.is_string()) continue;
        bool known = false;
        for (const auto& binding : toy::kit::character::MotionBindings) known = known || key == binding.key;
        if (!known) throw std::runtime_error("Unknown motion: " + key);
        names[key] = value.get<std::string>();
        value = numbers.value(key, 0);
    }
    project.presets.insert_or_assign(model, toy::kit::character::ParseCharacter(data.dump()));
}

Project Load(const fs::path& file)
{
    std::ifstream input(file);
    if (!input) throw std::runtime_error("Cannot open project file.");
    const auto data = Json::parse(input);

    Project project;
    data.at("name").get_to(project.name);
    // パスはプロジェクトファイルのあるフォルダが基準。
    project.assets = file.parent_path().generic_string() + "/";
    data.at("initialModel").get_to(project.initialModel);
    data.at("panelFont").get_to(project.panelFont);

    // 敵のモデルはディレクトリに置くだけで一覧に出る。
    const auto& enemy = data.at("enemy");
    const fs::path root = project.assets;
    std::error_code ec;
    const auto directory = root / data.at("enemyModelDirectory").get<std::string>();
    for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec))
    {
        const auto& path = it->path();
        if (path.extension() != ".gltf" || !toy::kit::character::ValidId(path.stem().string())) continue;
        AddPreset(project, path.lexically_relative(root).generic_string(), enemy, Json::object());
    }
    for (const auto& [model, patch] : data.at("models").items())
        AddPreset(project, model, enemy, patch);

    // 当たり判定の種類や接地の有無は、テスト用の固定値。
    const auto& source = data.at("testTarget");
    auto& target = project.target;
    source.at("model").get_to(target.model);
    source.at("scale").get_to(target.scale);
    source.at("yaw").get_to(target.yawOffsetDeg);
    const auto& box = source.at("colliderScale");
    target.colliderScale = Vector3(box.at(0).get<float>(), box.at(1).get<float>(), box.at(2).get<float>());
    target.colliderFlags = toy::C_FOOT | toy::C_BODY | toy::C_PLAYER_TEAM;
    target.enableGroundPose = false;
    target.maxHp = 100;
    const auto& idle = source.at("idle");
    if (idle.is_string()) idle.get_to(project.targetIdleName);
    else idle.get_to(project.targetIdle);
    return project;
}
} // namespace

std::vector<fs::path> FindProjects()
{
    std::vector<fs::path> found;
    std::error_code ec;
    for (fs::directory_iterator it("Game", ec), end; !ec && it != end; it.increment(ec))
    {
        const auto file = it->path() / "Assets" / "studio.json";
        std::error_code missing;
        if (fs::is_regular_file(file, missing)) found.push_back(file);
    }
    std::sort(found.begin(), found.end());
    return found;
}

void OpenProject(const fs::path& file)
{
    try { current = Load(file); }
    catch (const std::exception& e)
    {
        current = {};
        current.error = file.generic_string() + " : " + e.what();
        std::cerr << current.error << '\n';
    }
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
