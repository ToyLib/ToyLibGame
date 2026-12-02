#pragma once

#include "Graphics/VisualComponent.h"

#include <span>

namespace toy {

class UnlitMeshComponent : public VisualComponent
{
public:
    struct Style
    {
        Vector3 color { 1.0f, 1.0f, 1.0f };
        float opacity { 1.0f };
        bool depthWrite { true };
        bool cullBackFaces { false };
        bool useFog { false };
    };

    UnlitMeshComponent(Actor* owner, int drawOrder = 100,
                       VisualLayer layer = VisualLayer::Object3D);
    ~UnlitMeshComponent() override;

    // Position, normal and UV vertex layout, with optional triangle indices.
    void SetVertexArray(std::shared_ptr<VertexArray> geometry);

    // Actor-local positions, three per triangle. An empty or incomplete list clears the mesh.
    void SetTriangles(std::span<const Vector3> vertices);
    void SetStyle(const Style& style) { mStyle = style; }

    void GatherRenderItems(RenderQueue& queue) override;

    // Reuse the same draw path for several meshes owned by one visual component.
    // The caller keeps geometry alive until the renderer has finished using it.
    static void QueueMesh(RenderQueue& queue, const VisualComponent& visual,
                          VertexArray& geometry, const Style& style, int drawOrder);

private:
    Style mStyle;
};

} // namespace toy
