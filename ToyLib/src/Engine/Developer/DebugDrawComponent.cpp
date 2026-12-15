#include "Engine/Developer/DebugDrawComponent.h"
#include "Engine/Developer/DebugMonitor.h"

#include "Engine/Developer/DebugDraw.h"
#include "Engine/Developer/DebugDrawSystem.h"

#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"

#include "Render/IRenderer.h"

#include "Asset/Geometry/VertexArray.h"

#include <vector>

namespace toy
{

DebugDrawComponent::DebugDrawComponent(Actor* owner,
                                       int drawOrder,
                                       VisualLayer layer)
    : WireframeComponent(owner, drawOrder, layer)
{
}

void DebugDrawComponent::PreDraw()
{
    // 線分がないフレームは前回の頂点配列を破棄し、古い図形の再描画を防ぐ。
    DebugDrawSystem* sys = DebugDraw::GetSystem();
    if (!sys)
    {
        mVertexArray.reset();
        return;
    }

    const auto& lines = sys->GetLines();
    if (lines.empty())
    {
        mVertexArray.reset();
        return;
    }

    // ----------------------------------------------------------
    // 1 line = 2 verts
    // ----------------------------------------------------------
    const unsigned int numVerts   = static_cast<unsigned int>(lines.size() * 2);
    const unsigned int numIndices = numVerts;

    std::vector<float> verts;
    std::vector<float> norms;
    std::vector<float> uvs;
    std::vector<unsigned int> indices;

    verts.reserve(numVerts * 3);
    norms.reserve(numVerts * 3);
    uvs.reserve(numVerts * 2);
    indices.reserve(numIndices);

    unsigned int vi = 0;

    for (const DebugLine& line : lines)
    {
        // A
        verts.push_back(line.a.x);
        verts.push_back(line.a.y);
        verts.push_back(line.a.z);

        norms.push_back(0.0f);
        norms.push_back(0.0f);
        norms.push_back(1.0f);

        uvs.push_back(0.0f);
        uvs.push_back(0.0f);

        indices.push_back(vi++);

        // B
        verts.push_back(line.b.x);
        verts.push_back(line.b.y);
        verts.push_back(line.b.z);

        norms.push_back(0.0f);
        norms.push_back(0.0f);
        norms.push_back(1.0f);

        uvs.push_back(0.0f);
        uvs.push_back(0.0f);

        indices.push_back(vi++);
    }

    mVertexArray = std::make_shared<VertexArray>(
        numVerts,
        verts.data(),
        norms.data(),
        uvs.data(),
        numIndices,
        indices.data()
    );
}

void DebugDrawComponent::GatherRenderItems(RenderQueue& q)
{
    if (!mIsVisible)
    {
        return;
    }

    Actor* owner = GetOwner();
    if (!owner)
    {
        return;
    }

    Application* app = owner->GetApp();
    if (!app)
    {
        return;
    }

    const auto* monitor = app->GetDebugMonitor();
    if (!monitor || !monitor->AreDebugLinesVisible())
    {
        return;
    }

    toy::IRenderer* renderer = app->GetRenderer();
    if (!renderer)
    {
        return;
    }

    PreDraw();

    if (!mVertexArray)
    {
        return;
    }

    // デバッグ線はワールド座標で蓄積済みなので、単位行列を渡してそのまま描く。
    QueueLines(q, *mVertexArray, true, Matrix4::Identity, renderer->GetWireColor(), GetDrawOrder());
}

} // namespace toy
