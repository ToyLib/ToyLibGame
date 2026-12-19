#pragma once

#include "Graphics/VisualComponent.h"
#include "Graphics/Effect/ParticleDesc.h"

#include <memory>

namespace toy
{

class IParticleBackend;
class RenderQueue;

//=============================================================================
// ParticleComponent
//  Actor に取り付ける粒子エフェクト。生成時の描画 API に合わせてバックエンドを選ぶ。
//  描画レイヤーと合成方法を設定し、粒子の更新と描画データの生成はバックエンドに委ねる。
//=============================================================================
class ParticleComponent : public VisualComponent
{
public:
    using Desc = ParticleDesc;

public:
    ParticleComponent(class Actor* owner, int drawOrder = 20);
    ~ParticleComponent() override;

    void Init(const Desc& desc);

    void Start();
    void Stop();
    void Reset();

    void OnUpdate(float deltaTime) override;
    void GatherRenderItems(RenderQueue& outQueue) override;

private:
    Desc mDesc {};
    std::unique_ptr<IParticleBackend> mBackend;
};

} // namespace toy
