#include "KitCharacter/CharacterFile.h"
#include "Utils/JsonHelper.h"
#include <cstdio>
#include <limits>
#include <type_traits>
#include <fstream>
#include <stdexcept>

namespace toy::kit::character {
bool ValidMotions(const CharacterData& c, std::size_t clipCount)
{
    for (const auto& binding : MotionBindings)
    {
        if (!c.UsesMotion(binding)) continue;
        const int index = c.motions.*binding.member;
        if (index < 0 || static_cast<std::size_t>(index) >= clipCount) return false;
    }
    if (c.role == CharacterRole::Player)
    {
        for (const auto& binding : PlayerMotionBindings)
            if (static_cast<std::size_t>(c.player.motions.*binding.member) >= clipCount) return false;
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

namespace {
using Json = nlohmann::json;

Json Box(const Collider& collider)
{
    return {{"offset", collider.offset}, {"scale", collider.scale}};
}

template<class Enum, std::size_t N>
Enum ReadEnum(const Json& object, const char* key, const char* const (&names)[N])
{
    const auto& value = object.at(key);
    for (std::size_t i = 0; i < N; ++i)
        if (value == names[i]) return static_cast<Enum>(i);
    throw std::runtime_error(std::string("Invalid character field: ") + key);
}

Json Encode(const CharacterData& c)
{
    Json data = {
        {"version", 8}, {"role", RoleNames[static_cast<int>(c.role)]}, {"id", c.id}, {"name", c.name}, {"model", c.model},
        {"enableGroundPose", c.enableGroundPose},
        {"footstepSound", c.footstepSound}, {"footstepVolume", c.footstepVolume},
        {"scale", c.scale}, {"yaw", c.yaw},
        {"body", Box(c.body)},
        {"vision", {{"fov", c.fov}, {"distance", c.sight},
                    {"nearDistance", c.nearDistance}, {"requireLOS", c.requireLOS}}}
    };
    const auto& look = c.appearance;
    data["appearance"] = {
        {"font", look.font}, {"candidateTexture", look.candidateTexture},
        {"lockedTexture", look.lockedTexture}, {"rootBone", look.rootBone},
        {"fontSize", look.fontSize}, {"nameColor", look.nameColor},
        {"showHpOnNameBoard", look.showHpOnNameBoard},
        {"useSceneNameBoard", look.useSceneNameBoard},
        {"nameMaxDistance", look.nameMaxDistance}, {"nameFadeDistance", look.nameFadeDistance},
        {"nameHeight", look.nameHeight}, {"toon", look.toon}, {"contour", look.contour}
    };
    for (const auto& binding : MotionBindings)
        if (c.UsesMotion(binding)) data["motions"][binding.key] = c.motions.*binding.member;
    if (c.role == CharacterRole::Player)
    {
        auto& player = data["player"];
        for (const auto& binding : PlayerMotionBindings)
            player["motions"][binding.key] = c.player.motions.*binding.member;
        player["lockOn"] = {{"enabled", c.player.lockOn}, {"breakDistance", c.player.breakDistance},
                            {"lostGraceSec", c.player.lostGraceSec}};
    }
    const auto& b = c.behavior;
    data["behavior"] = {
        {"routine", RoutineNames[static_cast<int>(b.standard.routine)]},
        {"trigger", TriggerNames[static_cast<int>(b.standard.trigger)]}
    };
    if (c.role == CharacterRole::Companion)
    {
        const auto& f = c.companion;
        data["companion"] = {{"followDistance", f.followDistance}, {"stopDistance", f.stopDistance},
                             {"maxLeaderDistance", f.maxLeaderDistance}, {"returnDistance", f.returnDistance}};
    }
    if (c.role == CharacterRole::Companion || c.role == CharacterRole::Enemy)
        data["targeting"] = {{"policy", TargetPolicyNames[static_cast<int>(b.targeting.policy)]},
                             {"switchCooldownSec", b.targeting.switchCooldownSec}};
    data["wanderRadius"] = b.wanderRadius;
    if (c.role == CharacterRole::NPC)
        for (const auto& p : ChaseParameters) data["chase"][p.key] = b.chase.*p.member;
    for (const auto& p : FleeParameters) data["flee"][p.key] = b.flee.*p.member;
    if (c.hasCombat)
    {
        auto& combat = data["combat"];
        combat = {{"hp", c.hp}, {"damage", c.damage}, {"attack", Box(c.attack)}, {"disengage", b.disengageDistance}};
        combat["despawnOnDeath"] = c.despawnOnDeath;
        combat["knockback"] = {{"enabled", c.knockback.enabled}, {"distance", c.knockback.distance},
                               {"duration", c.knockback.duration}};
        combat["approachOnAttack"] = b.personality.approachOnAttack;
        combat["maxApproach"] = b.personality.maxApproach;
        combat["style"] = CombatStyleNames[static_cast<int>(b.GetCombatStyle())];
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

// アセットルートの外を指すパスは受け付けない。
std::string AssetPath(const Json& value, bool allowEmpty)
{
    const auto text = value.get<std::string>();
    const std::filesystem::path path(text);
    bool outside = path.has_root_path() || (text.empty() && !allowEmpty);
    for (const auto& part : path) outside = outside || part == "..";
    if (outside) throw std::runtime_error("Invalid asset path: " + text);
    return text;
}

CharacterData Decode(const Json& data, const CharacterPresets& presets)
{
    const int version = Number(data.at("version"), 1, 8);
    const auto model = AssetPath(data.at("model"), false);
    const auto preset = presets.find(model);
    // version 3 以前は表示設定などをファイルに持たないため、モデルの初期値が必要。
    if (version < 4 && preset == presets.end())
        throw std::runtime_error("Old character file. Open and save it in ToyKit Character Designer: " + model);
    CharacterData c = preset != presets.end() ? preset->second : CharacterData{};
    c.model = model;
    if (data.contains("footstepVolume")) c.footstepVolume = Number(data.at("footstepVolume"), 0.f, 1.f);
    if (data.contains("footstepSound")) c.footstepSound = AssetPath(data.at("footstepSound"), true);
    c.role = CharacterRole::None;
    c.behavior.standard = {};
    c.behavior.style = CombatStyle::Custom;
    if (version >= 6)
    {
        c.role = ReadEnum<CharacterRole>(data, "role", RoleNames);
        const auto& behavior = data.at("behavior");
        auto& standard = c.behavior.standard;
        standard.routine = ReadEnum<Routine>(behavior, "routine", RoutineNames);
        standard.trigger = ReadEnum<CombatTrigger>(behavior, "trigger", TriggerNames);
        if (c.role != CharacterRole::NPC && standard.routine == Routine::Chase)
            throw std::runtime_error("Chase routine requires NPC role.");
    }
    if (version >= 5) c.hasCombat = data.contains("combat");
    else
    {
        const auto type = data.at("type").get<std::string>();
        if ((type != "npc" && type != "enemy") || (version < 4 && (type == "enemy") != c.hasCombat))
            throw std::runtime_error("Character type does not match model.");
        c.hasCombat = type == "enemy";
        c.role = c.hasCombat ? CharacterRole::Enemy : CharacterRole::NPC;
    }
    // 設定がない旧ファイルでは NPC だけが斜面に沿って傾いていた。
    c.enableGroundPose = data.value("enableGroundPose", c.role == CharacterRole::NPC);
    auto& b = c.behavior;
    if (c.role == CharacterRole::Companion)
    {
        if (version < 8 || !c.hasCombat || b.standard.routine != Routine::Idle || b.standard.trigger != CombatTrigger::OnSight)
            throw std::runtime_error("Companion requires version 8, combat, Idle and OnSight.");
        const auto& f = data.at("companion");
        c.companion.followDistance = Number(f.at("followDistance"), 0.f, 100.f);
        c.companion.stopDistance = Number(f.at("stopDistance"), 0.f, 100.f);
        c.companion.maxLeaderDistance = Number(f.at("maxLeaderDistance"), 0.f, 100.f);
        c.companion.returnDistance = Number(f.at("returnDistance"), 0.f, 100.f);
        if (!c.companion.IsValid()) throw std::runtime_error("Invalid companion distances.");
    }
    if (data.contains("targeting"))
    {
        const auto& t = data.at("targeting");
        b.targeting.policy = ReadEnum<TargetPolicy>(t, "policy", TargetPolicyNames);
        b.targeting.switchCooldownSec = Number(t.at("switchCooldownSec"), 0.f, 10.f);
    }
    data.at("id").get_to(c.id);
    data.at("name").get_to(c.name);
    if (!ValidId(c.id) || c.name.find('\0') != std::string::npos)
        throw std::runtime_error("Invalid character ID or name.");
    c.scale = Number(data.at("scale"), .1f, 6.f);
    c.yaw = Number(data.at("yaw"), -180.f, 180.f);
    c.body = ReadBox(data.at("body"));
    const auto& vision = data.at("vision");
    c.fov = Number(vision.at("fov"), 1.f, 180.f);
    c.sight = Number(vision.at("distance"), 1.f, 50.f);
    // 旧ファイルは従来の全方向半径 4、遮蔽判定なしを維持する。
    c.nearDistance = vision.contains("nearDistance") ? Number(vision.at("nearDistance"), 0.f, 50.f) : 4.f;
    c.requireLOS = vision.value("requireLOS", false);
    if (version >= 4)
    {
        const auto& source = data.at("appearance");
        auto& look = c.appearance;
        look.font = AssetPath(source.at("font"), true);
        look.candidateTexture = AssetPath(source.at("candidateTexture"), true);
        look.lockedTexture = AssetPath(source.at("lockedTexture"), true);
        source.at("rootBone").get_to(look.rootBone);
        // 既存ファイルでは Character と同じ表示の初期値を使う。
        if (source.contains("fontSize")) look.fontSize = Number(source.at("fontSize"), 1, 256);
        if (source.contains("nameColor"))
        {
            const auto& rgb = source.at("nameColor");
            if (!rgb.is_array() || rgb.size() != 3) throw std::runtime_error("Expected RGB nameColor.");
            for (size_t i = 0; i < 3; ++i) look.nameColor[i] = Number(rgb.at(i), 0.f, 1.f);
        }
        if (source.contains("showHpOnNameBoard"))
            source.at("showHpOnNameBoard").get_to(look.showHpOnNameBoard);
        look.nameHeight = Number(source.at("nameHeight"), -5.f, 30.f);
        look.useSceneNameBoard = source.value("useSceneNameBoard", !source.contains("nameMaxDistance"));
        if (source.contains("nameMaxDistance"))
            look.nameMaxDistance = Number(source.at("nameMaxDistance"), 0.f, 1000.f);
        if (source.contains("nameFadeDistance"))
            look.nameFadeDistance = Number(source.at("nameFadeDistance"), 0.f, 1000.f);
        look.toon = source.at("toon").get<bool>();
        look.contour = Number(source.at("contour"), .9f, 1.2f);
    }
    if (version >= 3)
    {
        // 従来の非戦闘キャラクターには徘徊半径がないため、未指定なら初期値を維持する。
        if (data.contains("wanderRadius"))
            b.wanderRadius = Number(data.at("wanderRadius"), .01f, 25.f);
        if (c.role == CharacterRole::NPC && data.contains("chase"))
            for (const auto& p : ChaseParameters)
                b.chase.*p.member = Number(data.at("chase").at(p.key), p.min, p.max);
        const auto& flee = data.at("flee");
        for (const auto& p : FleeParameters)
            b.flee.*p.member = Number(flee.at(p.key), p.min, p.max);
        if (b.flee.fleeDurationMin > b.flee.fleeDurationMax ||
            b.flee.observeDurationMin > b.flee.observeDurationMax)
            throw std::runtime_error("Invalid duration range.");
    }
    if (!c.hasCombat && version < 3)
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
    if (c.hasCombat)
    {
        const auto& combat = data.at("combat");
        c.hp = Number(combat.at("hp"), 1, 500);
        c.damage = Number(combat.at("damage"), 1, 100);
        c.attack = ReadBox(combat.at("attack"));
        c.despawnOnDeath = combat.value("despawnOnDeath", true);
        if (combat.contains("knockback"))
        {
            const auto& kb = combat.at("knockback");
            c.knockback.enabled = kb.at("enabled").get<bool>();
            c.knockback.distance = Number(kb.at("distance"), 0.f, 20.f);
            c.knockback.duration = Number(kb.at("duration"), 0.01f, 5.f);
        }
        b.personality.approachOnAttack = combat.value("approachOnAttack", false);
        b.personality.maxApproach = combat.contains("maxApproach")
            ? Number(combat.at("maxApproach"), 0.f, 20.f) : 2.5f;
        b.disengageDistance = Number(combat.at("disengage"), 1.f, 100.f);
        if (version >= 3)
        {
            const auto style = combat.contains("style")
                ? ReadEnum<CombatStyle>(combat, "style", CombatStyleNames) : CombatStyle::Custom;
            // 旧形式と Custom は全項目必須。プリセットでは個体固有の値だけ指定してもよい。
            if (style == CombatStyle::Custom || combat.contains("personality"))
            {
                const auto& values = combat.at("personality");
                if (!values.is_object()) throw std::runtime_error("Invalid combat.personality");
                for (const auto& p : CombatParameters)
                {
                    if (style != CombatStyle::Custom && !values.contains(p.key)) continue;
                    b.personality.*p.member = Number(values.at(p.key), p.min, p.max);
                }
            }
            b.SetCombatStyle(style);
        }
        else
        {
            // 旧形式は反撃型だけが半径3で徘徊していた。
            const bool retaliate = combat.at("retaliate").get<bool>();
            const float radius = Number(combat.at("wander"), 0.f, 25.f);
            b.wanderRadius = retaliate ? 3.f : radius > 0 ? radius : 4.f;
        }
    }
    if (version >= 2)
    {
        const auto& motions = data.at("motions");
        for (const auto& binding : MotionBindings)
        {
            if (!c.UsesMotion(binding)) continue;
            // 旧 NPC の移動クリップは flee のみ。徘徊・追跡の指定がなければ引き継ぐ。
            const bool fallback = !binding.AppliesTo(c.hasCombat) && !motions.contains(binding.key);
            const auto& clip = motions.at(fallback ? "flee" : binding.key);
            c.motions.*binding.member = Number(clip, 0, std::numeric_limits<int>::max());
        }
    }
    else if (c.role == CharacterRole::NPC)
        c.motions.wander = c.motions.chase = c.motions.flee;
    if (version >= 7 && c.role == CharacterRole::Player)
    {
        const auto& player = data.at("player");
        const auto& motions = player.at("motions");
        for (const auto& binding : PlayerMotionBindings)
            c.player.motions.*binding.member = Number(motions.at(binding.key), 0, std::numeric_limits<int>::max());
        const auto& lock = player.at("lockOn");
        lock.at("enabled").get_to(c.player.lockOn);
        c.player.breakDistance = Number(lock.at("breakDistance"), 1.f, 100.f);
        c.player.lostGraceSec = Number(lock.at("lostGraceSec"), 0.f, 5.f);
    }
    else
    {
        // 旧形式や Role 切り替え時は、読み込み済みの有効なクリップで補う。
        const auto& m = c.motions;
        c.player.motions = {m.idle, m.flee, m.idle, m.flee, m.idle, m.idle, m.idle};
        if (c.hasCombat)
            c.player.motions = {m.idle, m.chase, m.idle, m.strafe, m.attack, m.hitReact, m.death};
    }
    return c;
}
} // namespace

std::string CharacterJson(const CharacterData& character)
{
    return Encode(character).dump(2) + "\n";
}

CharacterData ParseCharacter(const std::string& json, const CharacterPresets& presets)
{
    return Decode(Json::parse(json), presets);
}

CharacterData ReadCharacter(const std::filesystem::path& file, const CharacterPresets& presets)
{
    std::ifstream input(file);
    if (!input) throw std::runtime_error("Cannot open character file.");
    return Decode(Json::parse(input), presets);
}

void SaveCharacter(const std::filesystem::path& directory, const CharacterData& c, bool overwrite)
{
    const auto data = Encode(c);
    Decode(data, {});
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
} // namespace toy::kit::character
