#pragma once

#include "Graphics/VisualComponent.h"
#include "Graphics/Effect/ParticleDesc.h"

#include <memory>

namespace toy
{

class IParticleBackend;
class RenderQueue;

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

    void Update(float deltaTime) override;
    void GatherRenderItems(RenderQueue& outQueue) override;

private:
    Desc mDesc {};
    std::unique_ptr<IParticleBackend> mBackend;
};

} // namespace toy
