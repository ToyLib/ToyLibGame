#include "Graphics/Effect/ParticleComponent.h"

#include "Graphics/Effect/IParticleBackend.h"
#include "../../Render/RenderResourceFactory.h"

namespace toy
{

ParticleComponent::ParticleComponent(Actor* owner, int drawOrder)
    : VisualComponent(owner, drawOrder, VisualLayer::Effect3D)
    , mBackend(render::CreateParticleBackend(owner))
{
}

ParticleComponent::~ParticleComponent() = default;

void ParticleComponent::Init(const Desc& desc)
{
    if (!desc.IsValid()) return;
    mDesc = desc;

    SetBlendAdd(desc.render.additive);
    SetLayer(VisualLayer::Effect3D);

    if (mBackend)
    {
        mBackend->Init(mDesc);
    }
}

void ParticleComponent::Start()
{
    if (mBackend)
    {
        mBackend->Start();
    }
}

void ParticleComponent::Stop()
{
    if (mBackend)
    {
        mBackend->Stop();
    }
}

void ParticleComponent::Reset()
{
    if (mBackend)
    {
        mBackend->Reset();
    }
}

void ParticleComponent::OnUpdate(float deltaTime)
{
    if (mBackend)
    {
        mBackend->Update(deltaTime);
    }
}

void ParticleComponent::GatherRenderItems(RenderQueue& outQueue)
{
    if (!IsVisible())
    {
        return;
    }

    if (mBackend)
    {
        mBackend->GatherRenderItems(outQueue, *this);
    }
}

} // namespace toy
