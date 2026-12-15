#pragma once

namespace toy {

struct DebugInfo
{
    unsigned int drawCallCount {};
    unsigned int queuedItemCount {}; // バケット間の重複を含まない RenderQueue の要素数
};

// Draw 1 回分。ImGui は対象外。capture は全 SceneCapture の合計。
struct RenderStats
{
    DebugInfo main {};
    DebugInfo capture {};
    unsigned int captureCount {};    // キュー構築まで進んだキャプチャ数
    unsigned int shadowDrawCallCount {}; // main.drawCallCount の内数（全カスケード）

    void AddDrawCall(bool isCapture)
    {
        ++(isCapture ? capture : main).drawCallCount;
    }

    void RecordQueue(bool isCapture, unsigned int itemCount)
    {
        if (isCapture)
        {
            ++captureCount;
            capture.queuedItemCount += itemCount;
        }
        else
        {
            main.queuedItemCount = itemCount;
        }
    }
};

} // namespace toy
