#include "Graphics/Effect/ParticleJson.h"
#include "KitPrefab/StudioObject.h"
#include "KitCharacter/CharacterFile.h"
#include "Asset/AssetManager.h"
#include "Asset/StudioPaths.h"
#include "Asset/Geometry/Mesh.h"
#include "Audio/SoundComponent.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Graphics/Effect/ParticleComponent.h"
#include "Graphics/Mesh/MeshComponent.h"
#include "Physics/ColliderComponent.h"
#include "Physics/BoundingVolumeComponent.h"
#include "Physics/ColliderFlags.h"
#include "Physics/GravityComponent.h"
#include "Utils/JsonHelper.h"
#include <fstream>
#include <cmath>

namespace toy::kit {
namespace {
using Json = nlohmann::json;
namespace fs = std::filesystem;

void Check(bool valid, const char* key)
{
    if (!valid) throw std::invalid_argument(key);
}

StudioObject Decode(const Json& j)
{
    StudioObject o;
    Check(j.at("format") == "ToyKit.Object.1", "Unsupported object format");
    o.id = j.at("id").get<std::string>();
    Check(character::ValidId(o.id), "Invalid object ID");
    auto prefix = [](const char* folder) { return std::string(StudioPaths::Root) + "/" + folder + "/"; };
    auto asset = [&](const std::string& file, const char* folder) {
        const fs::path path(file);
        Check(file.starts_with(prefix(folder)) && path.has_filename() && path.lexically_normal() == path &&
              file.find_first_of("\\:") == std::string::npos && file.find('\0') == std::string::npos, folder);
    };
    auto number = [](const Json& value) {
        Check(value.is_number() && std::isfinite(value.get<float>()), "Expected finite number");
        return value.get<float>();
    };
    auto xyz = [&](const Json& v) {
        Check(v.is_array() && v.size() == 3, "Expected XYZ");
        return Vector3(number(v[0]), number(v[1]), number(v[2]));
    };
    o.model = j.at("model").get<std::string>();
    asset(o.model, o.model.starts_with(prefix(StudioPaths::Models)) ? StudioPaths::Models : StudioPaths::Objects);
    o.scale = number(j.at("scale"));
    Check(o.scale > 0, "Invalid scale");
    o.offset = xyz(j.at("offset"));
    o.rotation = xyz(j.at("rotation"));
    o.shadow = j.at("shadow").get<bool>();
    o.toon = j.at("toon").get<bool>();
    if (j.contains("outline"))
    {
        const auto& line = j.at("outline");
        o.outline.factor = number(line.at("factor"));
        o.outline.start = xyz(line.at("start"));
        o.outline.end = xyz(line.at("end"));
        o.outline.cycleSec = number(line.at("cycleSec"));
        Check(o.outline.factor >= 1 && o.outline.cycleSec >= 0, "Invalid outline");
    }
    const auto& box = j.at("collider");
    o.wall = box.at("wall").get<bool>();
    o.ground = box.at("ground").get<bool>();
    o.ceiling = box.at("ceiling").get<bool>();
    o.gravity = box.value("gravity", false);
    o.boxOffset = xyz(box.at("offset"));
    o.boxScale = xyz(box.at("scale"));
    Check(o.boxScale.x > 0 && o.boxScale.y > 0 && o.boxScale.z > 0, "Invalid collider scale");
    const auto& sound = j.at("sound");
    o.sound = sound.at("file").get<std::string>();
    if (!o.sound.empty()) asset(o.sound, StudioPaths::SE);
    o.loop = sound.at("loop").get<bool>();
    o.volume = number(sound.at("volume"));
    Check(o.volume >= 0 && o.volume <= 1, "Invalid volume");
    if (j.contains("particles")) j.at("particles").get_to(o.particles);
    if (!j.contains("smoke")) return o;
    const auto& smoke = j.at("smoke");
    o.smokeTexture = smoke.at("texture").get<std::string>();
    if (!o.smokeTexture.empty()) asset(o.smokeTexture, StudioPaths::Textures);
    o.emitter = xyz(smoke.at("offset"));
    o.size = number(smoke.at("size"));
    o.rate = number(smoke.at("rate"));
    o.lift = number(smoke.at("lift"));
    if (smoke.contains("maxParticles"))
    {
        const auto& count = smoke.at("maxParticles");
        Check(count.is_number_integer() && count >= 1 && count <= 65536, "Invalid particle count");
        o.maxParticles = count.get<int>();
    }
    if (smoke.contains("life")) o.life = number(smoke.at("life"));
    if (smoke.contains("ramp")) o.ramp = number(smoke.at("ramp"));
    Check(o.life > 0 && o.ramp >= 0, "Invalid particle timing");
    Check(o.size > 0 && o.rate > 0, "Invalid particle size or rate");
    return o;
}
} // namespace

std::string ObjectJson(const StudioObject& o)
{
    auto xyz = [](Vector3 v) { return Json::array({v.x, v.y, v.z}); };
    Json result{
        {"format","ToyKit.Object.1"}, {"id",o.id}, {"model",o.model}, {"scale",o.scale},
        {"offset",xyz(o.offset)}, {"rotation",xyz(o.rotation)}, {"toon",o.toon}, {"shadow",o.shadow},
        {"outline", {{"factor",o.outline.factor}, {"start",xyz(o.outline.start)},
                     {"end",xyz(o.outline.end)}, {"cycleSec",o.outline.cycleSec}}},
        {"collider", {{"wall",o.wall}, {"ground",o.ground}, {"ceiling",o.ceiling}, {"gravity",o.gravity},
                      {"offset",xyz(o.boxOffset)}, {"scale",xyz(o.boxScale)}}},
        {"sound", {{"file",o.sound}, {"loop",o.loop}, {"volume",o.volume}}},
        {"particles",o.particles}
    };
    if (!o.smokeTexture.empty())
        result["smoke"] = {{"texture",o.smokeTexture}, {"offset",xyz(o.emitter)},
                   {"size",o.size}, {"rate",o.rate}, {"lift",o.lift},
                   {"maxParticles",o.maxParticles}, {"life",o.life}, {"ramp",o.ramp}};
    return result.dump(2);
}

StudioObject ReadObject(const std::filesystem::path& file)
{
    std::ifstream in(file);
    auto o = Decode(Json::parse(in));
    Check(file.stem() == o.id, "Object ID must match filename");
    return o;
}

void SaveObject(const std::filesystem::path& file, const StudioObject& object, const std::string& original)
{
    auto data = Json::parse(ObjectJson(object));
    Check(Decode(data).id == file.stem(), "Object ID must match filename");
    if (original.empty())
        Check(JsonHelper::CreateNewFile(file, data), "Cannot create file. Check ID and permissions.");
    else
    {
        Check(original == ObjectJson(ReadObject(file)), "File changed on disk. Reload or Save As.");
        Check(JsonHelper::ReplaceWithBackup(file, data), "Backup or save failed.");
    }
}

Cube StudioObject::Bounds(Cube mesh) const
{
    // 寸法を変更しても箱の中心は移動させない。
    const auto center = (mesh.min + mesh.max) * .5f;
    mesh.min = mesh.min - center;
    mesh.max = mesh.max - center;
    return BoundingVolumeComponent::AdjustedBounds(mesh, center + offset + boxOffset, boxScale);
}

namespace {
// Designer とシーンの両方で、Actor の時間に合わせて輪郭色を更新する。
class OutlineCycle final : public Component
{
public:
    OutlineCycle(Actor* owner, MeshComponent* mesh) : Component(owner), mMesh(mesh) {}

    void Configure(const ObjectOutline& style)
    {
        mStyle = style;
        Update(0);
    }

    void Update(float dt) override
    {
        mElapsed += dt;
        if (mElapsed > mStyle.cycleSec) mElapsed = 0;
        const float t = mStyle.cycleSec > 0 ? mElapsed / mStyle.cycleSec : 0;
        mMesh->SetContourColor(mStyle.start * (1 - t) + mStyle.end * t);
    }

private:
    MeshComponent* mMesh;
    ObjectOutline mStyle;
    float mElapsed = 0;
};
}

void StudioObject::ApplyMesh(MeshComponent& mesh) const
{
    mesh.SetLocalPositon(offset);
    mesh.SetToonRender(toon);
    mesh.SetEnableShadow(shadow);
    mesh.SetContourFactor(outline.factor);
    auto* owner = mesh.GetOwner();
    auto* cycle = owner->GetComponent<OutlineCycle>();
    if (!cycle && outline.factor > 1 && outline.cycleSec > 0)
        cycle = owner->CreateComponent<OutlineCycle>(&mesh);
    if (cycle) cycle->Configure(outline);
    else mesh.SetContourColor(outline.start);
}

void StudioObject::ApplySmoke(ParticleComponent& effect) const
{
    if (smokeTexture.empty()) return;
    auto texture = effect.GetOwner()->GetApp()->GetAssetManager()->GetTexture(smokeTexture);
    if (!texture) return;
    effect.SetTexture(texture);
    ParticleDesc desc;
    desc.mode = ParticleMode::Smoke;
    desc.maxParticles = maxParticles;
    desc.particleLife = life;
    desc.spawnRampSec = ramp;
    desc.worldSpaceOffset = true;
    desc.size = size;
    desc.spawnRatePerSec = rate;
    desc.lift = lift;
    desc.emitterOffset = emitter;
    effect.Init(desc);
    effect.Start();
}

void StudioObject::Place(Actor& actor, const ScenePlacement& item) const
{
    auto asset = actor.GetApp()->GetAssetManager()->GetMesh(model);
    if (!asset) return;
    actor.SetActorID(item.type);
    actor.SetPosition(item.position);
    actor.SetScale(item.scale.value_or(scale));
    actor.SetRotation(Quaternion::Concatenate(Quaternion::FromEulerDegrees(rotation), item.rotation));
    auto* mesh = actor.CreateComponent<MeshComponent>();
    mesh->SetMesh(asset);
    ApplyMesh(*mesh);
    if (wall || ground || ceiling || gravity)
    {
        auto* collider = actor.CreateComponent<ColliderComponent>();
        const auto box = Bounds(BoundingVolumeComponent::MeshBounds(asset->GetVertexArray()));
        collider->GetBoundingVolume()->ComputeBoundingVolume(box.min, box.max);
        collider->SetFlags((wall ? C_WALL : 0) | (ground ? C_GROUND : 0) |
                           (ceiling ? C_CEILING : 0) | (gravity ? C_FOOT : 0));
        collider->SetEnabled(true);
        if (gravity) actor.CreateComponent<GravityComponent>();
    }
    if (!sound.empty())
    {
        auto* audio = actor.CreateComponent<SoundComponent>();
        audio->SetSound(sound);
        audio->Enable3DSound(true);
        audio->SetLoop(loop);
        audio->SetVolume(volume);
        audio->Play();
    }
    for (const auto& ref : particles) LoadParticle(*actor.GetApp(),ref.type).Attach(actor,ref);
    if (!smokeTexture.empty()) ApplySmoke(*actor.CreateComponent<ParticleComponent>());
}
} // namespace toy::kit
