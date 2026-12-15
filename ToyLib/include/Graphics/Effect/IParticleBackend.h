#pragma once

#include "Graphics/Effect/ParticleDesc.h"


namespace toy
{

class Actor;
class VisualComponent;
class RenderQueue;

//=============================================================================
// IParticleBackend
//  粒子の再生制御と描画項目の収集を共通化する。
//  更新用バッファやシェーダーの扱いは描画 API ごとの実装に任せる。
//=============================================================================
class IParticleBackend
{
public:
    explicit IParticleBackend(Actor* owner)
        : mOwner(owner)
    {
    }

    virtual ~IParticleBackend() = default;

    virtual void Init(const ParticleDesc& desc) = 0;

    virtual void Start() = 0;
    virtual void Stop() = 0;
    virtual void Reset() = 0;

    virtual void Update(float deltaTime) = 0;

    virtual void GatherRenderItems(RenderQueue& outQueue,
                                   const VisualComponent& host) = 0;

protected:
    Actor* GetOwner() const
    {
        return mOwner;
    }

private:
    Actor* mOwner { nullptr };
};

} // namespace toy
