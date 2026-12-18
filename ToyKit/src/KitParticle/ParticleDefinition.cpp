#include "Utils/Log.h"
#include "KitParticle/ParticleJson.h"
#include "Graphics/Effect/ParticleComponent.h"
#include "Asset/AssetManager.h"
#include "KitStudio/StudioPaths.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include <fstream>
#include <cmath>

namespace toy::kit {
namespace fs = std::filesystem;
using Json = nlohmann::json;

namespace {
void Check(bool valid, const char* field)
{
    if (!valid)
    {
        throw std::invalid_argument(field);
    }
}

void ValidateId(const std::string& id)
{
    Check(!id.empty() && std::isalpha((unsigned char)id.front()) &&
          std::all_of(id.begin(), id.end(), [](unsigned char c){ return std::isalnum(c) || c == '_'; }) &&
          id.find("__") == std::string::npos, "Invalid particle ID");
}

Json XYZ(Vector3 v) { return {v.x,v.y,v.z}; }

Vector3 Vector(const Json& j)
{
    Check(j.is_array() && j.size() == 3, "Expected XYZ");
    for (auto& v : j)
    {
        Check(v.is_number() && std::isfinite(v.get<float>()), "Invalid vector");
    }
    return Vector3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
}

ParticleDefinition Decode(const Json& j)
{
    Check(j.at("format") == "ToyKit.Particle.1", "Unsupported particle format");
    ParticleDefinition p;
    p.id = j.at("id").get<std::string>();
    ValidateId(p.id);
    p.texture = j.at("texture").get<std::string>();
    const fs::path path(p.texture);
    Check(p.texture.starts_with(StudioPaths::Prefix(StudioPaths::Textures)) && path.has_filename() &&
          path.lexically_normal() == path && p.texture.find_first_of("\\:") == std::string::npos &&
          p.texture.find('\0') == std::string::npos, "Invalid particle texture");
    auto& d = p.desc;
    const auto mode = std::find(std::begin(ParticleModes), std::end(ParticleModes), j.at("mode").get<std::string>());
    Check(mode != std::end(ParticleModes), "Unknown particle mode");
    d.mode = ParticleMode(mode - std::begin(ParticleModes));
    const auto& n = j.at("maxParticles");
    Check(n.is_number_integer() && n >= 1 && n <= 65536, "Invalid particle count");
    d.maxParticles = n.get<uint32_t>();
    auto number = [&](const char* key, float min = 0.f) {
        const auto& value = j.at(key);
        Check(value.is_number() && std::isfinite(value.get<float>()) && value.get<float>() >= min, key);
        return value.get<float>();
    };
    d.componentLife = number("componentLife");
    d.particleLife = number("particleLife", .01f);
    d.size = number("size", .01f);
    d.spawnRatePerSec = number("spawnRatePerSec");
    d.spawnRampSec = number("spawnRampSec");
    d.spread = number("spread");
    d.gravity = number("gravity");
    d.lift = number("lift");
    d.opacity = number("opacity");
    Check(d.opacity <= 1, "Invalid opacity");
    d.tint = Vector(j.at("tint"));
    d.emitterOffset = Vector(j.at("emitterOffset"));
    d.fieldExtent = Vector(j.at("fieldExtent"));
    Check(d.fieldExtent.x > 0 && d.fieldExtent.y > 0 && d.fieldExtent.z > 0, "Invalid field extent");
    d.wind = Vector(j.at("wind"));
    d.additiveBlend = j.at("additiveBlend").get<bool>();
    d.warmStart = j.at("warmStart").get<bool>();
    d.respawnTop = j.at("respawnTop").get<bool>();
    d.studio = true;
    return p;
}
}

void to_json(Json& j, const ParticleRef& r)
{
    j = {{"type",r.type},{"offset",XYZ(r.offset)},{"scale",r.scale}};
    if (r.followCamera)
    {
        j["followCamera"] = true;
    }
}

void from_json(const Json& j, ParticleRef& r)
{
    r.type = j.at("type").get<std::string>();
    ValidateId(r.type);
    r.offset = Vector(j.value("offset", XYZ(Vector3::Zero)));
    r.scale = j.value("scale",1.f);
    Check(std::isfinite(r.scale) && r.scale > 0, "Invalid particle scale");
    r.followCamera = j.value("followCamera",false);
}

std::string ParticleJson(const ParticleDefinition& p)
{
    const auto& d = p.desc;
    return Json{
        {"format","ToyKit.Particle.1"},{"id",p.id},{"texture",p.texture},{"mode",ParticleModes[int(d.mode)]},
        {"maxParticles",d.maxParticles},{"particleLife",d.particleLife},{"componentLife",d.componentLife},
        {"size",d.size},{"spawnRatePerSec",d.spawnRatePerSec},{"spawnRampSec",d.spawnRampSec},
        {"gravity",d.gravity},{"spread",d.spread},{"lift",d.lift},{"warmStart",d.warmStart},
        {"additiveBlend",d.additiveBlend},{"tint",XYZ(d.tint)},{"opacity",d.opacity},
        {"emitterOffset",XYZ(d.emitterOffset)},{"wind",XYZ(d.wind)},{"fieldExtent",XYZ(d.fieldExtent)},
        {"respawnTop",d.respawnTop}
    }.dump(2);
}

ParticleDefinition ReadParticle(const fs::path& file)
{
    std::ifstream in(file);
    auto p = Decode(Json::parse(in));
    Check(p.id == file.stem(), "Particle ID must match filename");
    return p;
}

void SaveParticle(const fs::path& file, const ParticleDefinition& p, const std::string& original)
{
    auto data = Json::parse(ParticleJson(p));
    Check(Decode(data).id == file.stem(), "Particle ID must match filename");
    if (original.empty())
    {
        Check(JsonHelper::CreateNewFile(file,data), "Cannot create particle");
    }
    else
    {
        Check(original == ParticleJson(ReadParticle(file)), "File changed on disk. Reload or Save As.");
        Check(JsonHelper::ReplaceWithBackup(file,data), "Backup or save failed");
    }
}

std::vector<std::string> ParticleIds(Application& app)
{
    const fs::path assets(StudioPaths::Base(*app.GetAssetManager()));
    const StudioPaths paths(assets);
    std::vector<std::string> ids;
    if (!paths.Enabled())
    {
        return ids;
    }
    for (const auto& file : paths.Files(StudioPaths::Particles,{".json"}))
    {
        try
        {
            const auto id = ReadParticle(paths.Resolve(file)).id;
            if (std::find(ids.begin(), ids.end(), id) == ids.end())
            {
                ids.push_back(id);
            }
        }
        catch (const std::exception& e) { toy::LogError("%s: %s", file.c_str(), e.what()); }
    }
    return ids;
}

// 標準の保存先に見つからない場合は、サブフォルダーも含めて同じ ID の定義を探す。
ParticleDefinition LoadParticle(Application& app, const std::string& id)
{
    try
    {
        ValidateId(id);
        const fs::path assets(StudioPaths::Base(*app.GetAssetManager()));
        const StudioPaths paths(assets);
        auto file = paths.Directory(StudioPaths::Particles) / (id + ".json");
        if (!fs::exists(file))
        {
            for (const auto& rel : paths.Files(StudioPaths::Particles,{".json"}))
            {
                if (fs::path(rel).stem() == id)
                {
                    file = paths.Resolve(rel);
                    break;
                }
            }
        }
        return ReadParticle(file);
    }
    catch (const std::exception& e) { toy::LogError("Particle %s: %s",id.c_str(),e.what()); return {}; }
}

//=============================================================================
// パーティクルの取り付け
//  同じ Actor のコンポーネントだけを再利用できる。
//  定義内の位置と大きさに配置倍率を適用してから、配置先のオフセットを加える。
//=============================================================================
ParticleComponent* ParticleDefinition::Attach(Actor& actor, const ParticleRef& ref, ParticleComponent* reuse) const
{
    if (texture.empty() || (reuse && reuse->GetOwner() != &actor))
    {
        return nullptr;
    }
    const auto [textureMount, textureRelative] = actor.GetApp()->GetAssetManager()->SplitPath(texture);
    auto tex = actor.GetApp()->GetAssetManager()->GetTexture(textureMount, textureRelative);
    if (!tex)
    {
        return nullptr;
    }
    auto d = desc;
    d.studio = true;
    d.worldSpaceOffset = true;
    d.size *= ref.scale;
    d.fieldExtent = d.fieldExtent * ref.scale;
    d.emitterOffset = ref.offset + d.emitterOffset * ref.scale;
    auto* effect = reuse ? reuse : actor.CreateComponent<ParticleComponent>();
    effect->SetTexture(tex);
    effect->Init(d);
    effect->Start();
    return effect;
}
}
