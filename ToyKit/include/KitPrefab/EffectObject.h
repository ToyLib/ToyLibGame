#pragma once

#include "Engine/Core/Actor.h"
#include "Graphics/Effect/ParticleDesc.h"

#include <memory>
#include <optional>
#include <string>

namespace toy::kit {

class StaticObject;

struct EffectObjectDesc
{
    struct Particles
    {
        std::string texture;
        ParticleDesc desc;
    };

    struct PointLight
    {
        Vector3 color = Vector3::One;
        float intensity = 3.0f;
        float radius = 28.0f;
    };

    std::optional<Particles> particles;
    std::optional<PointLight> pointLight;
    float scale = 1.0f;
};

// IScene::CreateActor で単独配置するか、StaticObject のローカル座標に取り付ける。
class EffectObject final : public toy::Actor
{
public:
    EffectObject(Application* app, const EffectObjectDesc& desc, const Vector3& position);
    EffectObject(Application* app, const EffectObjectDesc& desc, StaticObject& parent,
                 const Vector3& localOffset = Vector3::Zero);
    void UpdateActor(float deltaTime) override;

private:
    class ParentLifetime;
    void CreateEffects(const EffectObjectDesc& desc);

    std::optional<std::weak_ptr<Actor* const>> mParent;
    Vector3 mLocalOffset = Vector3::Zero;
};

} // namespace toy::kit
