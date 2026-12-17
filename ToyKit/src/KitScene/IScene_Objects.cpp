#include "KitScene/IScene.h"
#include "KitStudio/StudioPaths.h"
#include "Asset/AssetManager.h"
#include "Asset/Geometry/Mesh.h"
#include "Graphics/Mesh/MeshComponent.h"
#include "KitObject/ObjectPlacement.h"
#include "KitObject/SceneCaptureData.h"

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
    if (definition.id.empty())
    {
        return nullptr;
    }
    const float life = definition.desc.componentLife;
    Actor* actor;
    if (life > 0)
    {
        mTimedParticles.push_back({std::make_unique<Actor>(mApp), life});
        actor = mTimedParticles.back().actor.get();
    }
    else
    {
        actor = CreateActor<Actor>();
    }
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

void IScene::BindCaptureTargets()
{
    std::map<std::string, ActorHandle> targets;
    if (auto* player = mCharacters.Player()) targets["Player"] = player->GetActorHandle();
    for (const auto* group : {&mLayout->staticObjects, &mLayout->npcs, &mLayout->companions})
    {
        for (const auto& item : *group)
        {
            if (item.targetId.empty()) continue;
            if (auto* binding = FindPreviewTarget(item.position))
            {
                auto* body = binding->prefab.Resolve();
                targets[item.targetId] = body ? body->GetActorHandle() : binding->actor;
            }
        }
    }
    for (const auto& item : mLayout->staticObjects)
    {
        if (!mMountedCaptureTypes.contains(item.type)) continue;
        mStaticFactories.at(item.type)(item);
        auto* binding = FindPreviewTarget(item.position);
        auto* actor = binding ? binding->actor.Resolve() : nullptr;
        auto* camera = actor ? actor->GetComponent<MountedCapture>() : nullptr;
        if (!camera || camera->attachment.mode == CaptureMount::World) continue;
        if (auto it = targets.find(item.captureTarget); it != targets.end())
            camera->Bind(it->second);
        else SDL_Log("Missing target %s for %s", item.captureTarget.c_str(), item.type.c_str());
    }
}

void IScene::RefreshStudioObjects()
{
    mParticleFactories.clear();
    for (const auto& id : ParticleIds(*mApp))
    {
        mParticleFactories.emplace(id, [this](const ScenePlacement& item) {
            auto definition = LoadParticle(*mApp, item.type);
            if (definition.id.empty())
            {
                return;
            }
            // Layout targets must remain valid even after a one-shot has finished.
            auto* actor = CreateActor<Actor>();
            PlaceParticle(*actor, std::move(definition), item.position, item.scale.value_or(1));
            BindPreview(item.position, actor);
        });
    }
    for (const auto& path : mStudioObjects)
    {
        mStaticFactories.erase(path);
    }
    mStudioObjects.clear();
    mMountedCaptureTypes.clear();
    const StudioPaths paths(StudioPaths::Base(*mApp->GetAssetManager()).string());
    if (!paths.Enabled())
    {
        return;
    }
    for (const auto& file : paths.Files(StudioPaths::Captures, {".json"}))
    {
        try
        {
            auto data = ReadCapture(paths.Resolve(file));
            auto type = "Capture/" + data.id;
            if (mStaticFactories.contains(type)) continue;
            if (data.attachment.mode != CaptureMount::World) mMountedCaptureTypes.insert(type);
            RegisterStaticObject(type, [this, data](const ScenePlacement& item) {
                auto* actor = CreateActor<Actor>();
                actor->SetPosition(item.position);
                actor->SetScale(item.scale.value_or(1.f));
                auto rotation = item.rotation;
                if (data.mode == CaptureMode::Water)
                    rotation = Quaternion::Concatenate(Quaternion(Vector3::UnitX, Math::ToRadians(90.f)), rotation);
                actor->SetRotation(rotation);
                auto instance = data;
                instance.surface = item.worldSurface.value_or(data.surface);
                AttachCapture(*actor, instance);
                if (!item.captureId.empty()) mCaptures.emplace(item.captureId, actor->GetHandle());
                BindPreview(item.position, actor);
            });
            mStudioObjects.push_back(type);
        }
        catch (const std::exception& e) { SDL_Log("%s: %s", file.c_str(), e.what()); }
    }
    for (const auto& file : paths.Files(StudioPaths::Objects, {".json"}))
    {
        try
        {
            auto object = ReadObject(mApp->GetAssetManager()->ResolvePath(file));
            const auto type = "Object/" + object.id;
            if (mStaticFactories.contains(type))
            {
                continue;
            }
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
        if (mStaticFactories.contains(path))
        {
            continue;
        }
        RegisterStaticObject(path, [this](const ScenePlacement& item) {
            auto mesh = mApp->GetAssetManager()->GetMesh(item.type);
            if (!mesh)
            {
                return;
            }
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

} // namespace toy::kit
