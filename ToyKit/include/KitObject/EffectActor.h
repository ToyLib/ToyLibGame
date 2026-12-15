#pragma once

#include "Engine/Core/Actor.h"
#include "Graphics/Effect/ParticleDesc.h"

#include <memory>
#include <optional>
#include <string>

namespace toy::kit {

class StaticObject;

// 粒子と点光源は個別に指定できる。光だけを配置する場合は particles を空にしておく。
struct EffectActorDesc
{
    struct Particles
    {
        std::string texture;
        ParticleDesc desc;
    };

    struct PointLight
    {
        Vector3 color   { Vector3::One };
        float intensity { 3.0f };
        float radius    { 28.0f };
    };

    std::optional<Particles> particles;
    std::optional<PointLight> pointLight;
    float scale { 1.0f };
};

//=============================================================================
// EffectActor
//  パーティクルと点光源を単独で配置するか、StaticObject に取り付ける。
//  取り付けた場合は親のローカル座標で位置を指定し、親の消滅に合わせて破棄する。
//=============================================================================
class EffectActor final : public toy::Actor
{
public:
    // 単独で配置するときの position はワールド座標。
    EffectActor(Application* app, const EffectActorDesc& desc, const Vector3& position);

    // 親に追従させる場合は親からの相対位置を渡す。省略すると親の原点に配置する。
    EffectActor(Application* app, const EffectActorDesc& desc, StaticObject& parent,
                 const Vector3& localOffset = Vector3::Zero);
    void UpdateActor(float deltaTime) override;

private:
    class ParentLifetime;
    void CreateEffects(const EffectActorDesc& desc);

    std::optional<std::weak_ptr<Actor* const>> mParent;
    Vector3 mLocalOffset { Vector3::Zero };
};

} // namespace toy::kit
