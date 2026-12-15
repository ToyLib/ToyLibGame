#include "KitCore/IScene.h"
#include "KitCharacter/CharacterCatalog.h"
#include "KitCharacter/CharacterFactory.h"
#include "Asset/AssetManager.h"
#include "Physics/PhysWorld.h"

namespace toy::kit {

struct IScene::Characters
{
    std::vector<std::unique_ptr<character::NPC>> npcs;
    std::vector<std::unique_ptr<character::Companion>> companions;
    std::vector<Spawner<character::Enemy>> spawners;
    SpawnGroup<character::Enemy> enemies{{
        .spawnFadeSec = 0.5f, .despawnDelaySec = 0.5f, .despawnFadeSec = 1.5f
    }};
};

IScene::IScene() = default;
IScene::~IScene() = default;

void IScene::ClearCharacters()
{
    mCharacters.reset();
    mCharacterPlayer = nullptr;
}

void IScene::PlaceCharacter(Prefab& body, const ScenePlacement& item)
{
    body.SetPosition(item.position);
    body.SetRotation(item.rotation);
    if (item.scale) body.SetScale(*item.scale);
    ConstrainToPlayArea(body);
    BindPreview(item.position, &body);
}

void IScene::SetCharacterPlayer(Prefab& body)
{
    mCharacterPlayer = &body;
    if (mLayout && mLayout->player) PlaceCharacter(body, *mLayout->player);
    else ConstrainToPlayArea(body);
}

void IScene::RemoveAutomatic(const std::string& id)
{
    if (!mCharacterNames.erase(id)) return;
    mNPCFactories.erase(id);
    mCompanionFactories.erase(id);
    mEnemyFactories.erase(id);
}

void IScene::RegisterNPC(std::string type, PlacementFactory fn)
{
    RemoveAutomatic(type);
    mNPCFactories.emplace(std::move(type), std::move(fn));
}

void IScene::RegisterCompanion(std::string type, PlacementFactory fn)
{
    RemoveAutomatic(type);
    mCompanionFactories.emplace(std::move(type), std::move(fn));
}

void IScene::RegisterEnemy(std::string type, EnemyFactory fn)
{
    RemoveAutomatic(type);
    mEnemyFactories.emplace(std::move(type), std::move(fn));
}

void IScene::RegisterNPC(std::string type, character::NPCFactory create)
{
    RegisterNPC(std::move(type), [this, create = std::move(create)](const ScenePlacement& item) {
        auto npc = create(mApp, item.position, mCharacterPlayer);
        if (!npc) return;
        PlaceCharacter(npc->GetBody(), item);
        npc->GetBody().EnableSensorDebugLines();
        mCharacters->npcs.push_back(std::move(npc));
    });
}

void IScene::RegisterCompanion(std::string type, character::CompanionFactory create)
{
    RegisterCompanion(std::move(type), [this, create = std::move(create)](const ScenePlacement& item) {
        if (!mCharacterPlayer)
        {
            SDL_Log("Companion %s requires SetCharacterPlayer in SpawnCharacters", item.type.c_str());
            return;
        }
        auto companion = create(mApp, item.position, *mCharacterPlayer);
        if (!companion) return;
        PlaceCharacter(companion->GetBody(), item);
        companion->GetBody().EnableSensorDebugLines();
        mCharacters->companions.push_back(std::move(companion));
    });
}

void IScene::RegisterEnemy(std::string type, character::EnemyFactory create)
{
    RegisterEnemy(std::move(type), [this, create = std::move(create)](const SpawnerDesc& desc) {
        SpawnEnemies(desc, create);
    });
}

void IScene::RefreshCharacters()
{
    if (!mApp) return;
    if (!mCharacters) mCharacters = std::make_unique<Characters>();
    while (!mCharacterNames.empty())
    {
        const auto id = mCharacterNames.begin()->first;
        RemoveAutomatic(id);
    }
    const auto catalog = character::ScanCharacters(mApp->GetAssetManager()->GetAssetsPath());
    for (const auto& [id, entry] : catalog)
    {
        if (mNPCFactories.contains(id) || mCompanionFactories.contains(id) || mEnemyFactories.contains(id)) continue;
        switch (entry.role)
        {
        case character::CharacterRole::NPC:
            RegisterNPC(id, character::MakeNPCFactory(entry.path));
            break;
        case character::CharacterRole::Companion:
            RegisterCompanion(id, character::MakeCompanionFactory(entry.path));
            break;
        case character::CharacterRole::Enemy:
            RegisterEnemy(id, character::MakeEnemyFactory(entry.path, character::EnemyTargeting::PlayerTeam));
            break;
        default:
            continue;
        }
        mCharacterNames.emplace(id, entry.name);
    }
}

void IScene::SpawnEnemies(SpawnerDesc desc, character::EnemyFactory create)
{
    ConfigureEnemySpawner(desc);
    // 再出現でも各個体の生成位置に合わせて地面の高さを取り直す。
    for (const auto& point : desc.points)
    {
        auto& spawner = mCharacters->spawners.emplace_back(desc.respawnDelaySec, [this, create, onTop = point.onTop](Vector3 pos) mutable
        {
            if (!create) return std::unique_ptr<character::Enemy>{};
            if (onTop.value_or(false))
            {
                if (SnapToTop(pos)) pos.y += 0.2f;
            }
            else if (!onTop.has_value())
            {
                toy::GroundHit ground;
                if (mApp->GetPhysWorld()->GetGroundHitAt(pos, ground)) pos.y = ground.y + 0.2f;
                else if (mHasGround) return std::unique_ptr<character::Enemy>{};
            }
            auto enemy = create(mApp, pos, mCharacterPlayer);
            // Spawner は失敗時に毎フレーム再試行する。定義の読み込み失敗時はシーン再読込まで止める。
            if (!enemy)
            {
                create = nullptr;
                return enemy;
            }
            enemy->GetBody().EnableSensorDebugLines();
            ConstrainToPlayArea(enemy->GetBody());
            return enemy;
        });
        spawner.AddPoint(point);
        spawner.Update(0.0f, mCharacters->enemies);
    }
}

void IScene::UpdateCharacters(float dt)
{
    if (!mCharacters) return;
    for (auto& npc : mCharacters->npcs) npc->Update(dt);
    auto canAct = [](const Humanoid& body) {
        return body.IsMovable() && !body.IsPlayingAnimationOnce();
    };
    for (auto& companion : mCharacters->companions)
        if (canAct(companion->GetBody())) companion->Update(dt);
    for (auto& spawner : mCharacters->spawners) spawner.Update(dt, mCharacters->enemies);
    mCharacters->enemies.Update(dt, canAct);
}
} // namespace toy::kit
