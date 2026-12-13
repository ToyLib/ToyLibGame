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

Snippets Generate(const Character& c)
{
    if (!ValidId(c.id)) return {};
    const std::string type = c.npc ? "NPC" : "Skirmisher";
    const auto signature = "std::unique_ptr<" + type + "> Make" + c.id +
        "(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)";
    const auto include = "#include \"" + type + ".h\"\n";
    Snippets result;
    result.header = "#pragma once\n" + include + "\nnamespace onitaiji {\n" + signature + ";\n}\n";
    result.registration = std::string(c.npc ? "RegisterNPC" : "RegisterEnemy") +
        "(" + Literal(c.id) + ", Make" + c.id + ");\n";

    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(3) << include;
    if (c.npc)
        out << "#include \"KitBehavior/FleeBehavior.h\"\n#include \"KitBehavior/MakeAgent.h\"\n";
    else
        out << "#include \"SkirmisherBehaviorPresets.h\"\n";
    out << "\nnamespace onitaiji {\n\n" << signature << "\n{\n";
    if (c.npc)
    {
        // FieldNPCs.cpp 内部のヘルパーに依存せず、単独でも利用できる形にする。
        out << "    toy::kit::CreatureDesc body;\n"
            << "    body.model = " << Literal(c.model) << ";\n"
            << "    body.displayName = " << Literal(c.name) << ";\n"
            << R"(    body.fontPath = "Font/rounded-mplus-1c-bold.ttf";
    body.colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_FOOT;
    body.cancelRootTranslationBone = "Hip";
    body.nameYOffset = 3.0f;
    body.enableVision = true;
    body.visionTargetMask = toy::C_BODY;
)";
    }
    else
        out << "    auto body = MakeSkirmisherBody(" << Literal(c.model) << ", " << Literal(c.name) << ");\n";

    auto vectorSetting = [&](const char* field, const std::array<float, 3>& v)
    {
        out << "    body." << field << " = Vector3(" << v[0] << "f, " << v[1] << "f, " << v[2] << "f);\n";
    };
    vectorSetting("colliderOffset", c.body.offset);
    vectorSetting("colliderScale", c.body.scale);
    out << "    body.scale = " << c.scale << "f;\n"
        << "    body.yawOffsetDeg = " << c.yaw << "f;\n"
        << "    body.visionFovDeg = " << c.fov << "f;\n"
        << "    body.visionMaxDist = " << c.sight << "f;\n";
    const auto& b = c.behavior;
    auto fields = [&](const char* prefix, const auto& desc, const auto& parameters)
    {
        for (const auto& p : parameters)
            out << "    " << prefix << p.key << " = " << (desc.*p.member) << "f;\n";
    };
    if (c.npc)
    {
        if (b.routine == onitaiji::Routine::Flee)
        {
            out << "    toy::kit::FleeBehaviorDesc ai;\n"
                << "    ai.idleAnim = " << c.motions.idle << ";\n"
                << "    ai.fleeAnim = " << c.motions.flee << ";\n";
            fields("ai.", b.flee, onitaiji::FleeParameters);
            out << "    auto behavior = std::make_unique<toy::kit::FleeBehavior>(ai);\n"
                << "    behavior->SetTarget(target);\n"
                << "    auto npc = toy::kit::MakeAgent(app, body, std::move(behavior), pos);\n";
        }
        else
            out << "    auto npc = toy::kit::MakeAgent(app, body, nullptr, pos);\n";
        out << "    npc->GetBody().PlayAnimation(" << c.motions.idle << ");\n"
            << "    return npc;\n";
    }
    else
    {
        out << "    body.maxHp = " << c.hp << ";\n";
        if (c.CanAttack())
        {
            out << "    EnableSkirmisherPunch(body);\n";
            vectorSetting("attackColliderOffset", c.attack.offset);
            vectorSetting("attackColliderScale", c.attack.scale);
            out << "    body.attackDamage = " << c.damage << ";\n";
        }
        out << "    SkirmisherBehaviorDesc ai;\n";
        for (const auto& binding : onitaiji::MotionBindings)
            out << "    ai.combat.motions." << binding.key << " = " << (c.motions.*binding.member) << ";\n";
        if (b.routine != onitaiji::Routine::Idle)
            out << "    ai.wanderRadius = " << b.wander << "f;\n";
        if (b.routine == onitaiji::Routine::Flee)
        {
            out << "    ai.roaming.emplace();\n";
            fields("ai.roaming->", b.flee, onitaiji::FleeParameters);
        }
        out << "    ai.combat.trigger = CombatTrigger::" << onitaiji::TriggerNames[static_cast<int>(b.trigger)] << ";\n";
        if (c.CanAttack())
        {
            out << "    ai.combat.disengageDistance = " << b.disengage << "f;\n";
            fields("ai.combat.personality.", b.personality, onitaiji::CombatParameters);
        }
        out << "    return MakeSkirmisher(app, pos, target, body, ai);\n";
    }
    result.source = out.str() + "}\n\n} // namespace onitaiji\n";
    return result;
}

} // namespace studio
