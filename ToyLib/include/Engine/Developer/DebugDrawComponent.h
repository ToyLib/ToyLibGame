#pragma once

#include "Graphics/Mesh/WireframeComponent.h"
#include <memory>

namespace toy
{

// DebugDrawSystem が集めた線分をワイヤーフレームの描画項目に変換する。
class DebugDrawComponent : public WireframeComponent
{
public:
    DebugDrawComponent(Actor* owner,
                       int drawOrder = 9999,
                       VisualLayer layer = VisualLayer::Object3D);

    void GatherRenderItems(class RenderQueue& q) override;
    void PreDraw();

private:
    std::shared_ptr<class VertexArray> mVertexArray;
};

} // namespace toy::kit
