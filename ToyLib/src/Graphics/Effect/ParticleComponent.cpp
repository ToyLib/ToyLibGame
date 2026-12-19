#include "ParticleInitial.h"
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

bool ParticleComponent::Configure(const ParticleDesc& desc)
{
    if (!mEmitter.Configure(desc)) return false;
    mConfigured = true;
    SetBlendAdd(desc.render.additive);
    return true;
}

void ParticleComponent::Play()
{
    if (mEmitter.State() == ParticleState::Paused) Resume();
    else if (!mEmitter.Emitting()) Restart();
}

void ParticleComponent::Restart()
{
    if (!mConfigured || !mBackend) return;
    mBackend->Initialize(mEmitter.Settings());
    mEmitter.Restart();
}

void ParticleComponent::OnUpdate(float dt)
{
    if (mBackend && mEmitter.Advance(dt))
        mBackend->Update({dt, mEmitter.Elapsed(), particle::Origin(mEmitter.Settings(), *GetOwner()),
                          mEmitter.Emitting()});
}

void ParticleComponent::GatherRenderItems(RenderQueue& queue)
{
    if (mBackend && IsVisible() && mEmitter.Visible())
        mBackend->GatherRenderItems(queue, *this);
}
} // namespace toy
