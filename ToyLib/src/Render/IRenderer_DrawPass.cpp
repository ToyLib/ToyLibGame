//==============================================================================
// IRenderer_DrawPass.cpp
//  - 描画パスの実行、視点ごとのキュー構築の呼び出し
//==============================================================================

#include "BucketTraversal.h"
#include "FrameQueueBuilder.h"
#include "Render/IRenderer.h"
#include "Render/LightingManager.h"
#include "Render/IRenderOverlay.h"
#include <utility>

namespace toy {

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
        if (render::IsUI(it))
        {
            return;
        }
        SDL_assert(it.dispatch && "RenderItem.dispatch must be set");
        DrawItem(it, RenderPass::Shadow, cascadeIndex);
    });
}


//==============================================================================
// Main Draw
//==============================================================================
void IRenderer::Draw(IRenderOverlay* overlay)
{
    mRenderStats = {};

    if (!BeginFrame())
    {
        // BeginFrame失敗時もキューは破棄する。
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

    BuildFrameQueue();

    if (IsShadowEnabled())
    {
        const auto before = GetDrawCallCount();
        DrawShadowPass();
        mRenderStats.shadowDrawCallCount = GetDrawCallCount() - before;
    }
    RestoreAfterShadowPass();

    if (!mLightingManager || mLightingManager->IsAtmosphereEnabled()) DrawSkyPass();
    DrawWorldPass();
    DrawOverlayScreenPass();

    if (mPost.stage0.type != PostEffectType::None || mPost.stage1.type != PostEffectType::None)
    {
        DrawPostEffectPass();
    }

    DrawUIPass();
    DrawFadePass();
    if (overlay)
    {
        overlay->Submit();
    }
    EndFrame();
}

//==============================================================================
// キャプチャ中はメインカメラ基準のシャドウマップに対応するライト行列を維持する。
//==============================================================================
void IRenderer::BuildFrameQueue(const Actor* hidden)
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
    if (mMainViewOnly && !mIsDrawingCapture)
        builder.Build(std::span(&mMainViewOnly, 1), vp, lightMatrices);
    else
        builder.Build(mVisualComps, vp, lightMatrices, hidden);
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
