#pragma once
#include "Graphics/Effect/ParticleDesc.h"
#include <filesystem>
#include <vector>

namespace toy {
class Application;
class Actor;
class ParticleComponent;

inline constexpr const char* ParticleModes[] = {"Spark", "Water", "Smoke", "SnowField"};

struct ParticleRef
{
    std::string type;
    Vector3 offset = Vector3::Zero;
    float scale = 1;
    bool followCamera = false;
};

struct ParticleDefinition
{
    std::string id, texture;
    ParticleDesc desc;
    ParticleComponent* Attach(Actor& actor, const ParticleRef& ref = {}, ParticleComponent* reuse = nullptr) const;
};

std::string ParticleJson(const ParticleDefinition& value);
ParticleDefinition ReadParticle(const std::filesystem::path& file);
void SaveParticle(const std::filesystem::path& file, const ParticleDefinition& value, const std::string& original);
ParticleDefinition LoadParticle(Application& app, const std::string& id);
std::vector<std::string> ParticleIds(Application& app);
bool EditParticles(Application& app, std::vector<ParticleRef>& refs, bool environment);
}
