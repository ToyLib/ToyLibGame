#pragma once
#include "Graphics/Effect/ParticleDefinition.h"

#include "Asset/Geometry/Polygon.h"
#include "KitCore/SceneDesc.h"
#include <filesystem>

namespace toy {
class Actor;
class MeshComponent;
class ParticleComponent;
namespace kit {

struct ObjectOutline
{
    float factor = 1;
    Vector3 start = Vector3::Zero, end = Vector3::Zero;
    float cycleSec = 0;
};

struct StudioObject
{
    std::string id, model;
    float scale = 1;
    Vector3 rotation = Vector3::Zero, offset = Vector3::Zero;
    bool toon = false, shadow = true;
    ObjectOutline outline;
    bool wall = false, ground = false, ceiling = false, gravity = false;
    Vector3 boxOffset = Vector3::Zero, boxScale = Vector3::One;
    std::string sound;
    bool loop = true;
    float volume = 1;
    std::vector<ParticleRef> particles;
    // Legacy inline smoke from Object.1 files.
    std::string smokeTexture;
    Vector3 emitter = Vector3::Zero;
    int maxParticles = 64;
    float size = 1, rate = 12, lift = 2, life = .6f, ramp = 0;

    Cube Bounds(Cube mesh) const;
    void ApplyMesh(MeshComponent& mesh) const;
    void ApplySmoke(ParticleComponent& effect) const;
    void Place(Actor& actor, const ScenePlacement& item) const;
};

std::string ObjectJson(const StudioObject& object);
StudioObject ReadObject(const std::filesystem::path& file);
void SaveObject(const std::filesystem::path& file, const StudioObject& object, const std::string& original);

} // namespace kit
} // namespace toy
