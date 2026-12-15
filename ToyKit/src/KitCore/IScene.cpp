#include "Asset/StudioPaths.h"
#include "KitCore/IScene.h"

#include "Asset/AssetManager.h"
#include "Asset/Geometry/Mesh.h"
#include "Asset/Geometry/VertexArray.h"
#include "Graphics/Mesh/MeshComponent.h"
#include "Graphics/Mesh/UnlitMeshComponent.h"
#include "KitPrefab/Prefab.h"
#include "KitObject/ObjectPlacement.h"
#include "Physics/PhysWorld.h"
#include "Physics/ColliderComponent.h"
#include "Physics/BoundingVolumeComponent.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace toy::kit {

namespace {
void PlaceParticle(Actor& actor, ParticleDefinition definition, Vector3 position, float scale)
{
    actor.SetActorID(definition.id);
    actor.SetPosition(position);
    actor.SetScale(scale);
    definition.desc.useActorScale = true;
    definition.Attach(actor);
}
}

toy::Actor* IScene::PlayParticle(const std::string& type, const Vector3& position, float scale)
{
    auto definition = LoadParticle(*mApp, type);
    if (definition.id.empty()) return nullptr;
    const float life = definition.desc.componentLife;
    Actor* actor;
    if (life > 0)
    {
        mTimedParticles.push_back({std::make_unique<Actor>(mApp), life});
        actor = mTimedParticles.back().actor.get();
    }
    else actor = CreateActor<Actor>();
    PlaceParticle(*actor, std::move(definition), position, scale);
    return actor;
}

void IScene::UpdateParticles(float deltaTime)
{
    std::erase_if(mTimedParticles, [deltaTime](TimedParticle& p) {
        p.actor->Update(deltaTime);
        p.remaining -= deltaTime;
        return p.remaining <= 0;
    });
}

void IScene::RefreshStudioObjects()
{
    mParticleFactories.clear();
    for (const auto& id : ParticleIds(*mApp))
        mParticleFactories.emplace(id, [this](const ScenePlacement& item) {
            auto definition = LoadParticle(*mApp, item.type);
            if (definition.id.empty()) return;
            // Layout targets must remain valid even after a one-shot has finished.
            auto* actor = CreateActor<Actor>();
            PlaceParticle(*actor, std::move(definition), item.position, item.scale.value_or(1));
            BindPreview(item.position, actor);
        });
    for (const auto& path : mStudioObjects) mStaticFactories.erase(path);
    mStudioObjects.clear();
    const StudioPaths paths(mApp->GetAssetManager()->GetAssetsPath());
    if (!paths.Enabled()) return;
    for (const auto& file : paths.Files(StudioPaths::Objects, {".json"}))
    {
        try
        {
            auto object = ReadObject(std::filesystem::path(mApp->GetAssetManager()->GetAssetsPath()) / file);
            const auto type = "Object/" + object.id;
            if (mStaticFactories.contains(type)) continue;
            RegisterStaticObject(type, [this, object](const ScenePlacement& item) {
                auto* actor = CreateActor<toy::Actor>();
                PlaceObject(*actor, object, item);
                BindPreview(item.position, actor);
            });
            mStudioObjects.push_back(type);
        }
        catch (const std::exception& e) { SDL_Log("%s: %s", file.c_str(), e.what()); }
    }
    for (const auto& path : paths.Meshes(StudioPaths::Objects))
    {
        // 相対パスを配置 ID に使う。独自動作を登録済みならそちらを優先する。
        if (mStaticFactories.contains(path)) continue;
        RegisterStaticObject(path, [this](const ScenePlacement& item) {
            auto mesh = mApp->GetAssetManager()->GetMesh(item.type);
            if (!mesh) return;
            auto* actor = CreateActor<toy::Actor>();
            actor->SetPosition(item.position);
            actor->SetRotation(item.rotation);
            actor->SetScale(item.scale.value_or(1.f));
            actor->CreateComponent<toy::MeshComponent>()->SetMesh(mesh);
            BindPreview(item.position, actor);
        });
        mStudioObjects.push_back(path);
    }
}

class IScene::SkyWeatherActor : public Actor
{
public:
    explicit SkyWeatherActor(Application* app, WeatherManager& weather)
        : Actor(app), mWeather(weather)
    {
        mWeather.SetWeatherDome(CreateComponent<WeatherDomeComponent>());
        mWeather.SetWeatherOverlay(CreateComponent<WeatherOverlayComponent>());
    }

    void ChangeWeather(WeatherType weather) { mWeather.ChangeWeather(weather); }
    void UpdateActor(float deltaTime) override { mWeather.Update(deltaTime); }

private:
    WeatherManager& mWeather;
};

bool IScene::LoadEnvironment(const std::string& file)
{
    const auto path = (std::filesystem::path(mApp->GetAssetManager()->GetAssetsPath()) / file).string();
    if (mEnvironment) return mEnvironment->Path() == path && mEnvironment->Reload();
    auto env = std::make_unique<SceneEnvironment>(*mApp, mWeather, path);
    if (!mSkyWeather) mSkyWeather = CreateActor<SkyWeatherActor>(mWeather);
    if (!env->Reload())
    {
        SDL_Log("Failed to load environment %s", env->Path().c_str());
        return false;
    }
    mEnvironment = std::move(env);
    mApp->SetSceneEnvironment(mEnvironment.get());
    return true;
}

SceneEnvironment& IScene::EnsureEditorEnvironment()
{
    if (mEnvironment) return *mEnvironment;
    if (!mSkyWeather)
    {
        mSkyWeather = CreateActor<SkyWeatherActor>(mWeather);
        mWeather.SetLayers(false, false);
    }
    mEnvironment = std::make_unique<SceneEnvironment>(*mApp, mWeather, "");
    mApp->SetSceneEnvironment(mEnvironment.get());
    return *mEnvironment;
}

void IScene::SetSkyWeather(WeatherType weather)
{
    if (!mSkyWeather)
    {
        mSkyWeather = CreateActor<SkyWeatherActor>(mWeather);
    }
    mSkyWeather->ChangeWeather(weather);
}

//============================================================
// Init
//============================================================
void IScene::Init(const SceneContext& ctx)
{
    mApp = ctx.app;
    InitScene();
}

namespace {
void PlaceRegistered(const auto& items, const auto& factories)
{
    for (const auto& item : items)
    {
        const auto it = factories.find(item.type);
        if (it != factories.end()) it->second(item);
        else SDL_Log("Unregistered layout type: %s", item.type.c_str());
    }
}
}

bool IScene::SnapToTop(Vector3& position, const Vector3* source) const
{
    auto* target = source ? FindPreviewTarget(*source) : nullptr;
    auto* actor = target ? target->actor : nullptr;
    GroundHit hit;
    if (!mApp->GetPhysWorld()->GetNearestGroundHitAtXZ(position, hit, actor)) return false;
    position.y = hit.y;
    // 中心が原点の箱も底面で接地させる。キャラクターの原点は足元。
    if (actor && mLayout)
    {
        for (const auto& item : mLayout->staticObjects)
        {
            if (&item.position != source) continue;
            if (auto* collider = actor->GetComponent<ColliderComponent>())
            {
                actor->ComputeWorldTransform();
                position.y += actor->GetPosition().y - collider->GetBoundingVolume()->GetWorldAABB().min.y;
            }
            break;
        }
    }
    return true;
}

bool IScene::ReadLayout(const std::string& file)
{
    mLayoutRequested = true;
    if (mLayout) return false; // プレビューが参照している配置配列を差し替えない。
    const std::filesystem::path assets(mApp->GetAssetManager()->GetAssetsPath());
    auto path = assets / file;
    if (file.empty())
    {
        const auto dir = SceneDirectory(GetSceneID(), mApp->GetAssetManager()->GetAssetsPath());
        if (dir.empty()) return false;
        path = assets / dir / "Layout.json";
        std::error_code ec;
        if (!std::filesystem::exists(path, ec) && !ec)
        {
            // 宣言だけで編集を開始できる。初回保存まではファイルを作らない。
            mLayout.emplace();
            mLayout->sourcePath = path.string();
            mLayout->sourceJson = "{}";
            mLayout->newLayout = true;
            return true;
        }
    }
    mLayout = LoadSceneDesc(path.string());
    if (!mLayout) return false;
    if (!mLayout->grounds.empty()) SetPlayArea(PlaceGrounds(mLayout->grounds));
    if (!mLayout->staticObjects.empty() || !mLayout->particles.empty()) RefreshStudioObjects();
    // 固定位置の床を先に構築し、自動配置の小物は配列順に積み上げる。
    for (bool onTop : {false, true})
    {
        for (auto& item : mLayout->staticObjects)
        {
            if (item.onTop != onTop) continue;
            if (onTop) SnapToTop(item.position);
            PlaceRegistered(std::span(&item, 1), mStaticFactories);
            auto* target = FindPreviewTarget(item.position);
            if (!target || !target->actor) continue;
            target->actor->ComputeWorldTransform();
            if (onTop && SnapToTop(item.position, &item.position))
            {
                auto transform = target->get();
                transform.position = item.position;
                target->set(transform);
            }
        }
    }
    auto resolve = [this](ScenePlacement& item) {
        if (item.onTop) SnapToTop(item.position);
    };
    if (mLayout->player) resolve(*mLayout->player);
    for (auto& item : mLayout->npcs) resolve(item);
    for (auto& item : mLayout->companions) resolve(item);
    for (auto& item : mLayout->particles) resolve(item);
    PlaceRegistered(mLayout->particles, mParticleFactories);
    return true;
}

//============================================================
// InitScene
//  4フェーズをこの順で呼ぶ。派生Sceneは各フェーズだけを override する。
//============================================================
void IScene::InitScene()
{
    const auto dir = SceneDirectory(GetSceneID(), mApp->GetAssetManager()->GetAssetsPath());
    if (!dir.empty())
    {
        const auto file = dir + "Environment.json";
        std::error_code ec;
        if (std::filesystem::exists(std::filesystem::path(mApp->GetAssetManager()->GetAssetsPath()) / file, ec))
            LoadEnvironment(file);
    }
    DefineEnvironment();
    DefineWorld();
    if (!mLayoutRequested && !dir.empty()) ReadLayout({});
    if (mLayout) OnLayoutLoaded();
    SpawnCharacters();
    RefreshCharacters();
    // Player が生成されてから、Player を参照する NPC と敵を生成する。
    if (mLayout)
    {
        // 旧 Layout では仲間も npcs に入っていた。
        for (const auto& item : mLayout->npcs)
        {
            const auto& registry = mNPCFactories.contains(item.type) ? mNPCFactories : mCompanionFactories;
            if (auto it = registry.find(item.type); it != registry.end()) it->second(item);
            else SDL_Log("Unregistered layout type: %s", item.type.c_str());
        }
        PlaceRegistered(mLayout->companions, mCompanionFactories);
        PlaceRegistered(mLayout->spawners, mEnemyFactories);
    }
    DefineUI();
}

std::optional<PlayArea> IScene::PlaceGround(const GroundDesc& desc)
{
    return PlaceGrounds({&desc, 1});
}

std::optional<PlayArea> IScene::PlaceGrounds(std::span<const GroundDesc> grounds)
{
    std::optional<PlayArea> bounds;
    std::vector<Polygon> polygons;
    for (const auto& desc : grounds)
    {
        auto mesh = mApp->GetAssetManager()->GetMesh(desc.model);
        if (!mesh) continue;
        auto* actor = CreateActor<toy::Actor>();
        actor->SetPosition(desc.position);
        actor->SetRotation(desc.rotation);
        actor->SetScale(desc.scale);

        auto* component = actor->CreateComponent<toy::MeshComponent>();
        component->SetMesh(mesh);
        component->SetAxisScale(desc.axisScale);
        component->SetToonRender(false);
        component->SetEnableShadow(false);

        if (!desc.collision && !desc.autoPlayArea) continue;
        const auto world = component->LocalScaleMatrix() * actor->GetWorldTransform();
        for (const auto& vertices : mesh->GetVertexArray())
        {
            const auto part = vertices->GetWorldPolygons(world);
            if (desc.collision) polygons.insert(polygons.end(), part.begin(), part.end());
            if (!desc.autoPlayArea) continue;
            for (const auto& polygon : part)
            {
                for (const auto& point : {polygon.a, polygon.b, polygon.c})
                {
                    const Vector3 p{point.x, 0, point.z};
                    if (!bounds) bounds = PlayArea{p, p};
                    bounds->min.x = std::min(bounds->min.x, p.x);
                    bounds->min.z = std::min(bounds->min.z, p.z);
                    bounds->max.x = std::max(bounds->max.x, p.x);
                    bounds->max.z = std::max(bounds->max.z, p.z);
                }
            }
        }
    }
    // 物理ワールドの地形は一括登録。後のメッシュで先の地形を消さない。
    if (mHasGround || !polygons.empty()) mApp->GetPhysWorld()->SetGroundPolygons(polygons);
    mHasGround = !polygons.empty();
    return bounds;
}

void IScene::ConstrainToPlayArea(Prefab& prefab) const
{
    if (mPlayArea)
    {
        prefab.SetPositionBoundsXZ(mPlayArea->min, mPlayArea->max);
    }
}

void IScene::CreatePlayAreaBoundary(const Vector3& color)
{
    if (!mPlayArea || !mPlayAreaBoundary.empty())
    {
        return;
    }

    const auto& [min, max] = *mPlayArea;
    const float width = max.x - min.x;
    const float depth = max.z - min.z;
    if (!std::isfinite(width) || !std::isfinite(depth) || width <= 0.0f || depth <= 0.0f)
    {
        return;
    }

    constexpr int dashesPerSection = 4;
    constexpr float edgeInset = 0.04f;
    constexpr float stripWidth = 0.28f;
    constexpr float heightOffset = 0.08f;

    auto* actor = CreateActor<Actor>();
    const auto* world = mApp->GetPhysWorld();
    const auto addEdge = [&](const Vector3& start, const Vector3& along,
                             const Vector3& inward, float length)
    {
        // 大きく拡縮した地形でも辺ごとの描画区間数を抑える。
        const float dashSpacing = std::max(2.0f, length / 2048.0f);
        const float dashLength = dashSpacing * 0.625f;
        const float sectionLength = dashesPerSection * dashSpacing;
        for (float offset = 0.0f; offset < length; offset += sectionLength)
        {
            const float end = std::min(offset + sectionLength, length);
            std::vector<Vector3> triangles;
            for (float dash = offset; dash < end; dash += dashSpacing)
            {
                const auto a = start + along * (dash + std::min(0.25f, (end - dash) * 0.25f))
                                     + inward * edgeInset;
                const auto b = start + along * std::min(dash + 0.25f + dashLength, end)
                                     + inward * edgeInset;
                const auto strip = inward * stripWidth;
                Vector3 corners[] = {a, b, b + strip, a + strip};
                bool onGround = true;
                for (auto& corner : corners)
                {
                    GroundHit hit;
                    if (!world->GetGroundHitAt(corner, hit))
                    {
                        onGround = false;
                        break;
                    }
                    corner.y = hit.y + heightOffset;
                }
                if (onGround)
                {
                    triangles.insert(triangles.end(), {
                        corners[0], corners[1], corners[2],
                        corners[0], corners[2], corners[3],
                    });
                }
            }

            if (!triangles.empty())
            {
                auto* mesh = actor->CreateComponent<UnlitMeshComponent>(100, VisualLayer::Effect3D);
                mesh->SetStyle({.color = color, .depthWrite = false, .useFog = true});
                mesh->SetAlphaMultiplier(0.0f);
                mesh->SetTriangles(triangles);
                mPlayAreaBoundary.push_back({mesh, start + along * offset, start + along * end});
            }
        }
    };

    addEdge(Vector3(min.x, 0.0f, min.z), Vector3::UnitX, Vector3::UnitZ, width);
    addEdge(Vector3(min.x, 0.0f, max.z), Vector3::UnitX, Vector3::UnitZ * -1.0f, width);
    addEdge(Vector3(min.x, 0.0f, min.z), Vector3::UnitZ, Vector3::UnitX, depth);
    addEdge(Vector3(max.x, 0.0f, min.z), Vector3::UnitZ, Vector3::UnitX * -1.0f, depth);
}

void IScene::UpdatePlayAreaBoundary(const Vector3& observerPosition)
{
    constexpr float visibleDistance = 22.0f;
    constexpr float fullOpacityDistance = 6.0f;
    for (const auto& section : mPlayAreaBoundary)
    {
        const float dx = observerPosition.x - std::clamp(observerPosition.x, section.start.x, section.end.x);
        const float dz = observerPosition.z - std::clamp(observerPosition.z, section.start.z, section.end.z);
        const float distance = std::sqrt(dx * dx + dz * dz);
        const float t = std::clamp((visibleDistance - distance) / (visibleDistance - fullOpacityDistance),
                                   0.0f, 1.0f);
        section.mesh->SetAlphaMultiplier(t * t * (3.0f - 2.0f * t));
    }
}

//============================================================
// Unload
//============================================================
void IScene::Unload()
{
    ClearCharacters();
    mPreviewTargets.clear();
    UnloadScene();
    
    if (mHasGround)
    {
        mApp->GetPhysWorld()->SetGroundPolygons({});
        mHasGround = false;
    }

    mPlayAreaBoundary.clear();
    mPlayArea.reset();
    if (mEnvironment)
    {
        mApp->SetSceneEnvironment(nullptr);
        mEnvironment.reset();
    }
    mWeather.SetLayers(false, false);
    mWeather.SetWeatherDome(nullptr);
    mWeather.SetWeatherOverlay(nullptr);
    DestroyAllActors();
    mSkyWeather = nullptr;
    mApp = nullptr;
}

//============================================================
// DestroyAllActors
//============================================================
void IScene::DestroyAllActors()
{
    for (auto* actor : mActors)
    {
        if (actor)
        {
            actor->DestroyActor();
        }
    }
    mTimedParticles.clear();
    mActors.clear();
}

} // namespace toy::kit
