#include "KitPrefab/EffectObject.h"

#include "Asset/AssetManager.h"
#include "Engine/Core/Application.h"
#include "Graphics/Effect/ParticleComponent.h"
#include "Graphics/Light/PointLightComponent.h"
#include "KitPrefab/StaticObject.h"

namespace toy::kit {

// 親 Actor が破棄された後も、子から無効なポインタを参照しない。
class EffectObject::ParentLifetime final : public Component
{
public:
    explicit ParentLifetime(Actor* owner)
        : Component(owner), token(std::make_shared<Actor* const>(owner))
    {
    }

    const std::shared_ptr<Actor* const> token;
};

EffectObject::EffectObject(Application* app, const EffectObjectDesc& desc, const Vector3& position)
    : Actor(app)
{
    SetPosition(position);
    CreateEffects(desc);
}

EffectObject::EffectObject(Application* app, const EffectObjectDesc& desc, StaticObject& parent,
                           const Vector3& localOffset)
    : Actor(app), mLocalOffset(localOffset)
{
    auto* parentActor = parent.GetActor();
    auto* lifetime = parentActor->GetComponent<ParentLifetime>();
    if (!lifetime)
    {
        lifetime = parentActor->CreateComponent<ParentLifetime>();
    }
    mParent.emplace(lifetime->token);
    SetPosition(Vector3::Transform(mLocalOffset, parentActor->GetWorldTransform()));
    CreateEffects(desc);
}

void EffectObject::UpdateActor(float)
{
    if (!mParent)
    {
        return;
    }
    const auto parent = mParent->lock();
    if (!parent || (*parent)->GetState() == State::Dead)
    {
        DestroyActor();
        return;
    }
    SetPosition(Vector3::Transform(mLocalOffset, (*parent)->GetWorldTransform()));
}

void EffectObject::CreateEffects(const EffectObjectDesc& desc)
{
    SetScale(desc.scale);
    if (desc.particles)
    {
        const auto& config = *desc.particles;
        if (auto texture = GetApp()->GetAssetManager()->GetTexture(config.texture))
        {
            auto* effect = CreateComponent<ParticleComponent>();
            effect->SetTexture(texture);
            effect->Init(config.desc);
            effect->Start();
        }
    }
    if (desc.pointLight)
    {
        const auto& config = *desc.pointLight;
        auto* light = CreateComponent<PointLightComponent>();
        light->SetColor(config.color);
        light->SetIntensity(config.intensity);
        light->SetRadius(config.radius);
    }
}

} // namespace toy::kit
