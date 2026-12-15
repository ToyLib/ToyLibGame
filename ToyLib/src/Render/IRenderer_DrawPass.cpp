//==============================================================================
// IRenderer_DrawPass.cpp
//  - ポリライン用バッファ、描画パスの実行、視点ごとのキュー構築の呼び出し
//==============================================================================

#include "BucketTraversal.h"
#include "FrameQueueBuilder.h"
#include "Render/IRenderer.h"
#include "Engine/Developer/ImGuiSystem.h"
#include "Asset/Geometry/VertexArray.h"

#include <bit>
#include <limits>
#include <utility>

namespace toy {

void IRenderer::BeginPolylineFrame(std::size_t frameIndex)
{
    mPolylineFrameIndex = frameIndex;
    mPolylineBufferCursor = 0;
}

void IRenderer::ClearPolylineBuffers()
{
    mPolylineFrames.clear();
}

VertexArray* IRenderer::UploadPolyline(std::span<const Vector3> points, bool closed)
{
    constexpr auto maxPoints = static_cast<std::size_t>(std::numeric_limits<int>::max() / 2);
    if (points.size() < 2 || points.size() > maxPoints)
    {
        return nullptr;
    }

    mPolylineVertices.clear();
    mPolylineVertices.reserve(points.size() * 8);
    mPolylineIndices.clear();
    mPolylineIndices.reserve(points.size() * 2);
    for (const Vector3& point : points)
    {
        mPolylineVertices.insert(mPolylineVertices.end(), {point.x, point.y, point.z, 0, 1, 0, 0, 0});
    }

    const auto pointCount = static_cast<unsigned int>(points.size());
    for (unsigned int i = 1; i < pointCount; ++i)
    {
        mPolylineIndices.push_back(i - 1);
        mPolylineIndices.push_back(i);
    }
    if (closed && pointCount > 2)
    {
        mPolylineIndices.push_back(pointCount - 1);
        mPolylineIndices.push_back(0);
    }

    if (mPolylineFrameIndex >= mPolylineFrames.size())
    {
        mPolylineFrames.resize(mPolylineFrameIndex + 1);
    }
    auto& buffers = mPolylineFrames[mPolylineFrameIndex];
    if (mPolylineBufferCursor == buffers.size())
    {
        buffers.emplace_back();
    }
    auto& buffer = buffers[mPolylineBufferCursor];
    if (!buffer.geometry || pointCount > buffer.pointCapacity)
    {
        buffer.pointCapacity = std::bit_ceil(pointCount);
        buffer.geometry = std::make_unique<VertexArray>(buffer.pointCapacity);
    }
    if (!buffer.geometry->UploadStream(mPolylineVertices, mPolylineIndices))
    {
        buffer.geometry.reset();
        return nullptr;
    }
    ++mPolylineBufferCursor;
    return buffer.geometry.get();
}

//==============================================================================
// Bucket draw helpers
//  - bucket は「mFrameQueue.queue.Items() の index 配列」
//  - 各 Pass は bucket を走査して対応する RenderItem を描画する
//==============================================================================

void IRenderer::DrawBucket_World(const std::vector<uint32_t>& bucket)
{
    mFrameQueue.ForEachInBucket(bucket, [&](const RenderItem& it) {
        SDL_assert(it.dispatch && "RenderItem.dispatch must be set");
        DrawItem(it, RenderPass::World, -1);
    });
}

void IRenderer::DrawBucket_Shadow(const std::vector<uint32_t>& bucket, int cascadeIndex)
{
    mFrameQueue.ForEachInBucket(bucket, [&](const RenderItem& it) {
        if (render::IsUI(it)) return;
        SDL_assert(it.dispatch && "RenderItem.dispatch must be set");
        DrawItem(it, RenderPass::Shadow, cascadeIndex);
    });
}


//==============================================================================
// Main Draw
//==============================================================================
void IRenderer::Draw(ImGuiSystem* gui)
{
    mRenderStats = {};

    if (!BeginFrame())
    {
        // ★BeginFrame失敗時もキューは破棄する。
        //   ここで残すと、次にレンダラーが破棄される際に mSceneCaptureQueue
        //   (IRenderer基底クラスのメンバ)がVKRenderer::Shutdown()より後に
        //   破棄され、そのshared_ptr<IRenderTarget>が既に破棄済みの
        //   VkDeviceに対してvkDestroyFramebuffer等を呼んでクラッシュする。
        mSceneCaptureQueue.clear();
        return;
    }

    for (const auto& req : mSceneCaptureQueue)
    {
        DrawToRenderTarget(req);
    }
    mSceneCaptureQueue.clear();

    BuildFrameQueues();

    if (mEnableShadow)
    {
        const auto before = GetDrawCallCount();
        DrawShadowPass();
        mRenderStats.shadowDrawCallCount = GetDrawCallCount() - before;
    }
    RestoreAfterShadowPass();

    DrawSkyPass();
    DrawWorldPass();
    DrawOverlayScreenPass();

    if (mPost.stage0.type != PostEffectType::None || mPost.stage1.type != PostEffectType::None)
    {
        DrawPostEffectPass();
    }

    DrawUIPass();
    DrawFadePass();
    if (gui) gui->Submit();
    EndFrame();
}

//==============================================================================
// キャプチャ中はメインカメラ基準のシャドウマップに対応するライト行列を維持する。
//==============================================================================
void IRenderer::BuildFrameQueues()
{
    const Matrix4 vp = GetViewMatrix() * GetProjectionMatrix();
    if (!mIsDrawingCapture)
    {
        UpdateShadowLightMatrices();
    }

    std::array<Matrix4, kShadowCascadeCount> lightMatrices;
    for (int c = 0; c < kShadowCascadeCount; ++c)
    {
        lightMatrices[c] = GetLightSpaceMatrix(c);
    }

    FrameQueueBuilder builder{mFrameQueue, [this](const PipelineHandle& pipeline) {
        return GetPipelineSortKey(pipeline);
    }};
    builder.Build(mVisualComps, vp, lightMatrices);
    mRenderStats.RecordQueue(mIsDrawingCapture, static_cast<unsigned int>(mFrameQueue.queue.Items().size()));
}

IRenderer::SceneCaptureScope::SceneCaptureScope(IRenderer& renderer, const SceneCaptureRequest& request)
    : mRenderer(renderer)
    , mPreviousCapture(renderer.mIsDrawingCapture)
{
    mRenderer.PushCameraState();
    mSavedFrame = std::move(mRenderer.mFrameQueue);
    mRenderer.mIsDrawingCapture = true;

    // 従来どおりキャプチャの VP は view と proj から計算し、メインのキャッシュは維持する。
    mRenderer.mViewMatrix = request.view;
    mRenderer.mProjectionMatrix = request.proj;
    mRenderer.mInvView = request.view;
    mRenderer.mInvView.Invert();
}

IRenderer::SceneCaptureScope::~SceneCaptureScope()
{
    mRenderer.PopCameraState();
    mRenderer.mFrameQueue = std::move(mSavedFrame);
    mRenderer.mIsDrawingCapture = mPreviousCapture;
}

void IRenderer::DrawCaptureItems(const SceneCaptureRequest& request)
{
    render::ForEachCaptureItem(mFrameQueue, request, [this](const RenderItem& item) {
        DrawItem(item, RenderPass::World, -1);
    });
}

} // namespace toy
