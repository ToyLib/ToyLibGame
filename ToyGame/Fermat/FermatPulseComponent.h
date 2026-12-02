#pragma once

#include "Graphics/VisualComponent.h"
#include "Math/FermatMath.h"

#include <vector>

namespace fermat {

// 完全一致点や最接近記録を更新した点に、短時間だけ波紋と光を表示する。
class FermatPulseComponent final : public toy::VisualComponent
{
public:
    explicit FermatPulseComponent(toy::Actor* owner);
    void AddDiscovery(const FermatPoint& point);
    void Clear();
    void SetPresentationOpacity(float opacity) { mPresentationOpacity = opacity; }
    void Update(float deltaTime) override;
    void GatherRenderItems(toy::RenderQueue& queue) override;

private:
    struct Pulse
    {
        Vector3 position;
        Vector3 color;
        float age;
        float duration;
        float reach;
        bool exact;
    };

    std::vector<Pulse> mPulses;
    std::shared_ptr<toy::Texture> mHaloTexture;
    float mPresentationOpacity = 1.0f;
};

} // namespace fermat
