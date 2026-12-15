#pragma once

#include "Utils/MathUtil.h"
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace toy {

class VertexArray;

// フレームごとに折れ線の動的ジオメトリを再利用する。
class PolylineBufferPool
{
public:
    PolylineBufferPool();
    ~PolylineBufferPool();

    // GPU がこのスロットの使用を終えてから呼ぶ。
    void BeginFrame(std::size_t frameIndex);
    void Clear();
    VertexArray* Upload(std::span<const Vector3> points, bool closed);

private:
    struct Buffer
    {
        std::unique_ptr<VertexArray> geometry;
        unsigned int pointCapacity = 0;
    };
    std::vector<std::vector<Buffer>> mFrames;
    std::size_t mFrameIndex = 0;
    std::size_t mCursor = 0;
    std::vector<float> mVertices;
    std::vector<unsigned int> mIndices;
};

} // namespace toy
