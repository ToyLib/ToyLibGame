#pragma once

#include "Render/FrameQueue.h"
#include <array>
#include <functional>
#include <span>

namespace toy {

class VisualComponent;

// 1 視点分のキューを構築する。描画先の切り替えやライト行列の更新は呼び出し側で行う。
struct FrameQueueBuilder
{
    FrameQueue& frame;
    std::function<uint64_t(const PipelineHandle&)> pipelineSortKey;

    void Build(std::span<VisualComponent* const> visuals, const Matrix4& viewProjection,
               const std::array<Matrix4, kShadowCascadeCountMax>& lightMatrices);
    void Classify(uint32_t index);
    void Sort();
};

} // namespace toy
