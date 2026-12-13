#include "Factory.h"
#include <iomanip>
#include <locale>
#include <sstream>

namespace studio {

static std::string Literal(const std::string& text)
{
    std::ostringstream out;
    out << '"';
    for (unsigned char c : text)
    {
        if (c < 32 || c == 127)
            out << '\\' << std::oct << std::setw(3) << std::setfill('0') << int(c);
        else
        {
            if (c == '"' || c == '\\') out << '\\';
            out << char(c);
        }
    }
    return out.str() + '"';
}

Snippets Generate(const Character& c, const std::string& cppNamespace)
{
    using namespace toy::kit::character;
    if (!ValidId(c.id)) return {};
    const std::string type = c.npc ? "NPC" : "Skirmisher";
    const auto signature = "std::unique_ptr<toy::kit::character::" + type + "> Make" + c.id +
        "(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)";
    const std::string include = "#include \"KitCharacter/CharacterFactory.h\"\n";
    const std::string open = cppNamespace.empty() ? "" : "\nnamespace " + cppNamespace + " {\n";
    const std::string close = cppNamespace.empty() ? "" : "\n} // namespace " + cppNamespace + "\n";
    Snippets result;
    result.header = "#pragma once\n" + include + open + signature + ";\n" + close;
    result.registration = std::string(c.npc ? "RegisterNPC" : "RegisterEnemy") +
        "(" + Literal(c.id) + ", Make" + c.id + ");\n";

    // JSONと同じ生成経路を使い、ゲーム側のヘルパーや登録済みモデルに依存しない。
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(3) << std::boolalpha << include << open
        << "\n" << signature << "\n{\n"
        << "    toy::kit::character::Character c;\n"
        << "    c.id = " << Literal(c.id) << ";\n"
        << "    c.name = " << Literal(c.name) << ";\n"
        << "    c.model = " << Literal(c.model) << ";\n"
        << "    c.npc = " << c.npc << ";\n"
        << "    c.scale = " << c.scale << "f;\n"
        << "    c.yaw = " << c.yaw << "f;\n"
        << "    c.fov = " << c.fov << "f;\n"
        << "    c.sight = " << c.sight << "f;\n";
    const auto& look = c.appearance;
    out << "    c.appearance.font = " << Literal(look.font) << ";\n"
        << "    c.appearance.candidateTexture = " << Literal(look.candidateTexture) << ";\n"
        << "    c.appearance.lockedTexture = " << Literal(look.lockedTexture) << ";\n"
        << "    c.appearance.rootBone = " << Literal(look.rootBone) << ";\n"
        << "    c.appearance.nameHeight = " << look.nameHeight << "f;\n"
        << "    c.appearance.toon = " << look.toon << ";\n"
        << "    c.appearance.contour = " << look.contour << "f;\n";
    auto vectorSetting = [&](const char* field, const std::array<float, 3>& v)
    {
        out << "    c." << field << " = {" << v[0] << "f, " << v[1] << "f, " << v[2] << "f};\n";
    };
    vectorSetting("body.offset", c.body.offset);
    vectorSetting("body.scale", c.body.scale);
    if (!c.npc)
    {
        vectorSetting("attack.offset", c.attack.offset);
        vectorSetting("attack.scale", c.attack.scale);
        out << "    c.hp = " << c.hp << ";\n    c.damage = " << c.damage << ";\n";
    }
    for (const auto& binding : MotionBindings)
        if (binding.AppliesTo(c.npc))
            out << "    c.motions." << binding.key << " = " << (c.motions.*binding.member) << ";\n";

    const auto& b = c.behavior;
    out << "    c.behavior.routine = toy::kit::character::Routine::" << RoutineNames[static_cast<int>(b.routine)] << ";\n"
        << "    c.behavior.trigger = toy::kit::character::CombatTrigger::" << TriggerNames[static_cast<int>(b.trigger)] << ";\n";
    if (b.routine == Routine::Flee)
        for (const auto& p : FleeParameters)
            out << "    c.behavior.flee." << p.key << " = " << (b.flee.*p.member) << "f;\n";
    if (!c.npc)
        out << "    c.behavior.wander = " << b.wander << "f;\n";
    if (c.CanAttack())
    {
        out << "    c.behavior.disengage = " << b.disengage << "f;\n";
        for (const auto& p : CombatParameters)
            out << "    c.behavior.personality." << p.key << " = " << (b.personality.*p.member) << "f;\n";
    }
    out << "    return toy::kit::character::" << (c.npc ? "CreateNPC" : "CreateEnemy")
        << "(c, app, pos, target);\n}\n" << close;
    result.source = out.str();
    return result;
}

} // namespace studio
