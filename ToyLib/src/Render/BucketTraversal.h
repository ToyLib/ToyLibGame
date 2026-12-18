#pragma once

#include "Render/FrameQueue.h"
#include "Render/SceneCaptureRequest.h"

namespace toy::render {

//=============================================================================
// ForEachCaptureItem
//  OpenGL と Vulkan でキャプチャ対象と描画順を揃える。
//  画面用 UI やキャプチャ画像を参照する面は除外し、描画先の切り替えと復元は各実装で行う。
//=============================================================================
inline void ForEachCaptureItem(const FrameQueue& frame,
                               const SceneCaptureRequest& request, auto&& draw)
{
    const auto& buckets = frame.buckets;
    auto capture = [&](const RenderItem& item) {
        if (IsUI(item))
        {
            return;
        }
        switch (item.type)
        {
        case RenderItemType::SkyDome:
        case RenderItemType::Ocean:
        case RenderItemType::Mesh:
        case RenderItemType::SkinnedMesh:
        case RenderItemType::UnlitMesh:
        case RenderItemType::UnlitQuad:
        case RenderItemType::PointCloud:
        case RenderItemType::Particle:
            draw(item);
            break;
        default:
            // キャプチャを参照する Surface や画面用の描画は含めない。
            break;
        }
    };
    if (request.drawSky)
    {
        frame.ForEachInBucket(buckets.sky, capture);
    }
    if (!request.drawWorld)
    {
        return;
    }
    frame.ForEachInBucket(buckets.worldOpaque, capture);
    frame.ForEachInBucket(buckets.effectPre, capture);
    frame.ForEachInBucket(buckets.worldTransparent, capture);
    frame.ForEachInBucket(buckets.effectOverlay, capture);
}

} // namespace toy::render
