// Graphics/Effect/WireframeComponent.h
#pragma once

#include "Graphics/VisualComponent.h"
#include "Render/RenderQueue.h"

#include <memory>
#include <span>

namespace toy {

//------------------------------------------------------------
// WireframeComponent
//   ・単色の線分と輪郭の描画
//   ・RenderQueue 経由で GL_LINES 描画
//------------------------------------------------------------
class WireframeComponent : public VisualComponent
{
public:
    WireframeComponent(class Actor* owner,
                       int drawOrder,
                       VisualLayer layer = VisualLayer::Object3D);

    //--------------------------------------------------------
    // RenderQueue 用
    //--------------------------------------------------------
    void GatherRenderItems(RenderQueue& out) override;


    //--------------------------------------------------------
    // 設定
    //--------------------------------------------------------
    void SetVertexArray(std::shared_ptr<class VertexArray> vertex, bool indexed = false)
    {
        mWireGeometry = std::move(vertex);
        mIndexed = indexed;
    }

    // Actor のローカル座標。SetLines は頂点を2個ずつ線分として扱う。
    // 空または組を作れない頂点列を渡すと描画を消す。
    void SetLines(std::span<const Vector3> endpoints);
    // 3頂点以上を順につなぎ、最後の頂点を先頭につなぐ。
    void SetPolygonOutline(std::span<const Vector3> vertices);
    void SetDepthWrite(bool enabled) { mDepthWrite = enabled; }

    void SetColor(const Vector3& color) { mColor = color; }
    void SetEnableLight(bool b) { mEnableLight = b; }

protected:
    void QueueLines(RenderQueue& queue, int drawOrder) const;
    void QueueLines(RenderQueue& queue, VertexArray& geometry, bool indexed,
                    const Matrix4& world, const Vector3& color, int drawOrder) const;

private:
    std::shared_ptr<class VertexArray> mWireGeometry;
    bool mIndexed { false };
    bool mDepthWrite { true };
    Vector3 mColor { 1.0f, 1.0f, 1.0f };
    bool    mEnableLight { false };
};

} // namespace toy
