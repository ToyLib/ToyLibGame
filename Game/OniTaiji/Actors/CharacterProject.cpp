#include "CharacterProject.h"
#include "Physics/ColliderFlags.h"

namespace onitaiji {
namespace {
using namespace toy::kit::character;

Character DefaultCharacter(const std::string& model)
{
    Character c;
    c.model = model;
    c.npc = model == "Field/noriko.glb";
    c.id = c.npc ? "Noriko" : std::filesystem::path(model).stem().string();
    c.name = c.id;
    auto& look = c.appearance;
    look.font = "Font/rounded-mplus-1c-bold.ttf";
    if (!c.npc)
    {
        look.candidateTexture = "UI/candidate.png";
        look.lockedTexture = "UI/lockon.png";
    }
    auto& b = c.behavior;
    if (c.npc)
    {
        look.rootBone = "Hip";
        look.nameHeight = 3;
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
        look.toon = true;
        look.contour = 1.001f;
        c.name = "ウサギ団";
        b.routine = Routine::Flee;
        b.wander = 3;
        b.trigger = CombatTrigger::OnDamage;
        b.disengage = 30;
    }
    else if (c.id == "Dino" || c.id == "Orc")
    {
        look.nameHeight = 4.2f;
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

CharacterProject MakeProject()
{
    CharacterProject project;
    project.name = "OniTaiji";
    project.cppNamespace = "onitaiji";
    project.assets = "Game/OniTaiji/Assets/";
    project.initialModel = "Monsters/Big/Ninja.gltf";
    project.panelFont = "Font/rounded-mplus-1c-bold.ttf";

    project.reservedNpcIds = {{"Ninja", false}, {"Bunny", false}, {"Orc", false},
                              {"Dino", false}, {"Noriko", true}};

    namespace fs = std::filesystem;
    const fs::path root = project.assets;
    std::error_code ec;
    for (fs::directory_iterator it(root / "Monsters/Big", ec), end; !ec && it != end; it.increment(ec))
    {
        const auto& path = it->path();
        if (path.extension() != ".gltf" || !ValidId(path.stem().string())) continue;
        auto model = path.lexically_relative(root).generic_string();
        project.models.emplace(model, DefaultCharacter(model));
    }
    for (const auto* model : {"Field/noriko.glb", "Monsters/Big/Ninja.gltf", "Monsters/Big/Bunny.gltf",
                              "Monsters/Big/Dino.gltf", "Monsters/Big/Orc.gltf"})
        project.models.try_emplace(model, DefaultCharacter(model));

    // AIテストのターゲットはプレイヤーと同じ体格。入力とカメラはStudioが担当する。
    auto& target = project.target;
    target.model = "Hero/hero_f.gltf";
    target.scale = 0.1f;
    target.yawOffsetDeg = 180;
    target.colliderScale = Vector3(.5f, 1, .4f);
    target.colliderFlags = toy::C_FOOT | toy::C_BODY | toy::C_PLAYER_TEAM;
    target.enableGroundPose = false;
    target.maxHp = 100;
    project.targetIdle = 16;
    return project;
}
} // namespace

const toy::kit::character::CharacterProject& Characters()
{
    static const auto project = MakeProject();
    return project;
}
} // namespace onitaiji
