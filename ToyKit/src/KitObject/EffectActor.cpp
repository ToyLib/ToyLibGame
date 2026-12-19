#include "KitObject/EffectActor.h"

#include "Asset/AssetManager.h"
#include "Engine/Core/Application.h"
#include "Graphics/Effect/ParticleComponent.h"
#include "Graphics/Light/PointLightComponent.h"
#include "KitObject/StaticObject.h"

namespace toy::kit {

// 親 Actor が破棄された後も、子から無効なポインタを参照しない。
class EffectActor::ParentLifetime final : public Component
{
public:
    explicit ParentLifetime(Actor* owner)
        : Component(owner), token(std::make_shared<Actor* const>(owner))
    {
    }

    const std::shared_ptr<Actor* const> token;
};

EffectActor::EffectActor(Application* app, const EffectActorDesc& desc, const Vector3& position)
    : Actor(app)
{
    SetPosition(position);
    CreateEffects(desc);
}

EffectActor::EffectActor(Application* app, const EffectActorDesc& desc, StaticObject& parent,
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

void EffectActor::OnUpdate(float)
{
    // 単独配置なら位置を維持する。親に取り付けた場合は親の消滅に合わせて破棄する。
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

void EffectActor::CreateEffects(const EffectActorDesc& desc)
{
    SetScale(desc.scale);
    if (desc.particles)
    {
        const auto& config = *desc.particles;
        const auto [textureMount, textureRelative] = GetApp()->GetAssetManager()->SplitPath(config.texture);
        if (auto texture = GetApp()->GetAssetManager()->GetTexture(textureMount, textureRelative))
        {
            auto* effect = CreateComponent<ParticleComponent>();
            effect->SetTexture(texture);
            effect->Configure(config.desc);
            effect->Play();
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
