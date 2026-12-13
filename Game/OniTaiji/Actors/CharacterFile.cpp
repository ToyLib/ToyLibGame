#include "CharacterFile.h"
#include "Utils/JsonHelper.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <limits>
#include <type_traits>
#include <fstream>
#include <stdexcept>

namespace onitaiji {
Character DefaultCharacter(const std::string& model)
{
    Character c;
    c.model = model;
    c.npc = model == "Field/noriko.glb";
    c.id = c.npc ? "Noriko" : std::filesystem::path(model).stem().string();
    c.name = c.id;
    auto& b = c.behavior;
    if (c.npc)
    {
        c.name = "海苔子";
        b.routine = Routine::Flee;
        b.trigger = CombatTrigger::None;
        b.flee = {};
        b.flee.fleeDurationMax = 2.5f;
        c.motions.idle = 0;
        c.motions.flee = 1;
        c.scale = 3;
        c.body.scale = {0.7f, 1, 0.7f};
        c.sight = 10;
    }
    else if (c.id == "Ninja") c.name = "忍者";
    else if (c.id == "Bunny")
    {
        c.name = "ウサギ団";
        b.routine = Routine::Flee;
        b.wander = 3;
        b.trigger = CombatTrigger::OnDamage;
        b.disengage = 30;
    }
    else if (c.id == "Dino" || c.id == "Orc")
    {
        const bool dino = c.id == "Dino";
        c.name = dino ? "ディノ" : "オーク";
        c.hp = dino ? 30 : 50;
        c.damage = dino ? 10 : 15;
        c.fov = 90;
        c.sight = dino ? 20 : 15;
        b.routine = Routine::Idle;
        b.disengage = dino ? 40 : 30;
        auto& style = b.personality;
        if (dino)
        {
            style.moveSpeed = 9;
            style.retreatChance = .75f;
            style.retreatSec = 1;
        }
        else
        {
            style.moveSpeed = 5;
            style.attackCooldownSec = 1.6f;
            style.retreatChance = .15f;
            style.lowHpRetreatChance = .3f;
            style.strafeSpeed = 2;
        }
    }
    return c;
}

bool ValidMotions(const Character& c, std::size_t clipCount)
{
    for (const auto& binding : MotionBindings)
    {
        if (!binding.AppliesTo(c.npc)) continue;
        const int index = c.motions.*binding.member;
        if (index < 0 || static_cast<std::size_t>(index) >= clipCount) return false;
    }
    return true;
}

bool ValidId(const std::string& id)
{
    constexpr auto letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    return id.find_first_of(letters) == 0 &&
           id.find_first_not_of(std::string(letters) + "_0123456789") == std::string::npos &&
           id.find("__") == std::string::npos;
}

std::filesystem::path CharacterDirectory()
{
    char* dir = SDL_GetPrefPath("ToyLib", "ToyKitStudio");
    if (!dir) throw std::runtime_error(SDL_GetError());
    std::u8string base(reinterpret_cast<const char8_t*>(dir));
    SDL_free(dir);
    return std::filesystem::path(base) / "Characters";
}

std::vector<std::filesystem::path> CharacterFiles(const std::filesystem::path& directory)
{
    std::vector<std::filesystem::path> files;
    if (std::filesystem::exists(directory))
        for (const auto& item : std::filesystem::directory_iterator(directory))
            if (item.path().extension() == ".json" && item.is_regular_file())
                files.push_back(item.path());
    std::sort(files.begin(), files.end());
    return files;
}

namespace {
using Json = nlohmann::json;

Json Box(const Collider& collider)
{
    return {{"offset", collider.offset}, {"scale", collider.scale}};
}

Json Encode(const Character& c)
{
    Json data = {
        {"version", 3}, {"id", c.id}, {"name", c.name}, {"model", c.model},
        {"type", c.npc ? "npc" : "enemy"}, {"scale", c.scale}, {"yaw", c.yaw},
        {"body", Box(c.body)}, {"vision", {{"fov", c.fov}, {"distance", c.sight}}}
    };
    for (const auto& binding : MotionBindings)
        if (binding.AppliesTo(c.npc)) data["motions"][binding.key] = c.motions.*binding.member;
    const auto& b = c.behavior;
    data["routine"] = RoutineNames[static_cast<int>(b.routine)];
    // 選択中でないパターンの調整値も保存し、切り替えても元の設定に戻せるようにする。
    for (const auto& p : FleeParameters) data["flee"][p.key] = b.flee.*p.member;
    if (!c.npc)
    {
        data["wanderRadius"] = b.wander;
        auto& combat = data["combat"];
        combat = {{"hp", c.hp}, {"damage", c.damage}, {"attack", Box(c.attack)},
                  {"trigger", TriggerNames[static_cast<int>(b.trigger)]}, {"disengage", b.disengage}};
        for (const auto& p : CombatParameters) combat["personality"][p.key] = b.personality.*p.member;
    }
    return data;
}

// 数値変換前に範囲と整数型を検証し、壊れた設定を暗黙に丸めない。
template<typename T>
T Number(const Json& value, T low, T high)
{
    if (!value.is_number() || (std::is_integral_v<T> && !value.is_number_integer()))
        throw std::runtime_error("Invalid numeric type.");
    using Checked = std::conditional_t<std::is_integral_v<T>, double, T>;
    const auto number = value.get<Checked>();
    if (!(number >= low && number <= high))
        throw std::runtime_error("Invalid number or out of range.");
    return static_cast<T>(number);
}

Collider ReadBox(const Json& box)
{
    Collider result;
    const auto& offset = box.at("offset");
    const auto& scale = box.at("scale");
    if (!offset.is_array() || !scale.is_array() || offset.size() != 3 || scale.size() != 3)
        throw std::runtime_error("Expected XYZ collider values.");
    for (size_t i = 0; i < 3; ++i)
    {
        result.offset[i] = Number(offset.at(i), -20.f, 20.f);
        result.scale[i] = Number(scale.at(i), .01f, 10.f);
    }
    return result;
}

template<class Enum, size_t N>
Enum Choice(const Json& value, const char* const (&names)[N])
{
    for (size_t i = 0; i < N; ++i)
        if (value == names[i]) return static_cast<Enum>(i);
    throw std::runtime_error("Unknown behavior: " + value.dump());
}

Character Decode(const Json& data)
{
    const int version = Number(data.at("version"), 1, 3);
    Character c = DefaultCharacter(data.at("model").get<std::string>());
    auto& b = c.behavior;
    data.at("id").get_to(c.id);
    data.at("name").get_to(c.name);
    if (!ValidId(c.id) || c.name.find('\0') != std::string::npos)
        throw std::runtime_error("Invalid character ID or name.");
    if ((c.npc && (c.id == "Ninja" || c.id == "Bunny" || c.id == "Dino" || c.id == "Orc")) ||
        (!c.npc && c.id == "Noriko"))
        throw std::runtime_error("ID reserved for another character type.");
    if (data.at("type") != (c.npc ? "npc" : "enemy"))
        throw std::runtime_error("Character type does not match model.");
    c.scale = Number(data.at("scale"), .1f, 6.f);
    c.yaw = Number(data.at("yaw"), -180.f, 180.f);
    c.body = ReadBox(data.at("body"));
    const auto& vision = data.at("vision");
    c.fov = Number(vision.at("fov"), 1.f, 180.f);
    c.sight = Number(vision.at("distance"), 1.f, 50.f);
    if (version >= 3)
    {
        b.routine = Choice<Routine>(data.at("routine"), RoutineNames);
        if (c.npc && b.routine == Routine::Wander)
            throw std::runtime_error("NPCs support Idle or Flee.");
        const auto& flee = data.at("flee");
        for (const auto& p : FleeParameters)
            b.flee.*p.member = Number(flee.at(p.key), p.min, p.max);
        if (b.flee.fleeDurationMin > b.flee.fleeDurationMax ||
            b.flee.observeDurationMin > b.flee.observeDurationMax)
            throw std::runtime_error("Invalid duration range.");
    }
    if (c.npc && version < 3)
    {
        const auto& flee = data.at("flee");
        b.flee.moveSpeed = Number(flee.at("speed"), .1f, 12.f);
        b.flee.loseDistance = c.sight * 2.2f;
        // v1 は NPC のみ逃走設定にクリップ番号を保存していた。敵は標準値を引き継ぐ。
        if (version == 1)
        {
            c.motions.idle = Number(flee.at("idleClip"), 0, std::numeric_limits<int>::max());
            c.motions.flee = Number(flee.at("fleeClip"), 0, std::numeric_limits<int>::max());
        }
    }
    if (!c.npc)
    {
        const auto& combat = data.at("combat");
        c.hp = Number(combat.at("hp"), 1, 500);
        c.damage = Number(combat.at("damage"), 1, 100);
        c.attack = ReadBox(combat.at("attack"));
        b.disengage = Number(combat.at("disengage"), 1.f, 100.f);
        if (version >= 3)
        {
            b.wander = Number(data.at("wanderRadius"), .01f, 25.f);
            b.trigger = Choice<CombatTrigger>(combat.at("trigger"), TriggerNames);
            for (const auto& p : CombatParameters)
                b.personality.*p.member = Number(combat.at("personality").at(p.key), p.min, p.max);
        }
        else
        {
            // 旧形式は反撃型だけが半径3で逃走し、発見型は半径0で待機していた。
            const bool retaliate = combat.at("retaliate").get<bool>();
            const float radius = Number(combat.at("wander"), 0.f, 25.f);
            b.trigger = retaliate ? CombatTrigger::OnDamage : CombatTrigger::OnSight;
            b.routine = retaliate ? Routine::Flee : radius > 0 ? Routine::Wander : Routine::Idle;
            b.wander = retaliate ? 3.f : radius > 0 ? radius : 4.f;
        }
    }
    if (version >= 2)
    {
        const auto& motions = data.at("motions");
        for (const auto& binding : MotionBindings)
            if (binding.AppliesTo(c.npc))
                c.motions.*binding.member = Number(motions.at(binding.key), 0, std::numeric_limits<int>::max());
    }
    return c;
}
} // namespace

std::string CharacterJson(const Character& character)
{
    return Encode(character).dump(2) + "\n";
}

Character ReadCharacter(const std::filesystem::path& file)
{
    std::ifstream input(file);
    if (!input) throw std::runtime_error("Cannot open character file.");
    return Decode(Json::parse(input));
}

void SaveCharacter(const std::filesystem::path& directory, const Character& c, bool overwrite)
{
    const auto data = Encode(c);
    Decode(data);
    std::filesystem::create_directories(directory);
    const auto file = directory / (c.id + ".json");
    if (std::filesystem::exists(file))
    {
        if (!overwrite || !JsonHelper::ReplaceWithBackup(file, data))
            throw std::runtime_error("Could not back up and replace character file.");
        return;
    }
    const auto text = data.dump(2) + "\n";
#ifdef _WIN32
    auto* out = _wfopen(file.c_str(), L"wbx");
#else
    auto* out = std::fopen(file.c_str(), "wbx");
#endif
    if (!out) throw std::runtime_error("Cannot create character file.");
    const bool written = std::fwrite(text.data(), 1, text.size(), out) == text.size();
    if (std::fclose(out) != 0 || !written)
    {
        std::filesystem::remove(file);
        throw std::runtime_error("Failed to write character file.");
    }
}
} // namespace onitaiji
