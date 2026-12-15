#pragma once

#include <memory>

namespace toy {

class VertexArray;

namespace SkyDomeMeshGenerator {

// 空のドームを周方向に slices、縦方向に stacks 分割して頂点配列を生成する。
std::unique_ptr<VertexArray> CreateSkyDomeVAO(
    int slices = 32,
    int stacks = 16,
    float radius = 1.0f
);

} // namespace SkyDomeMeshGenerator
} // namespace toy
