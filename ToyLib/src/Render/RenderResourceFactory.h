#pragma once

#include <memory>

namespace toy {
class Actor;
class ITextureGPU;
class IVertexArrayBackend;
class IParticleBackend;

// 描画 API が未選択の間は GPU リソースを作らず nullptr を返す。
namespace render {
std::unique_ptr<ITextureGPU> CreateTextureGPU();
std::unique_ptr<IParticleBackend> CreateParticleBackend(Actor* owner);

std::unique_ptr<IVertexArrayBackend> CreateMesh(
    unsigned count, const float* positions, const float* normals, const float* uvs,
    unsigned indexCount, const unsigned* indices);
std::unique_ptr<IVertexArrayBackend> CreateSkinnedMesh(
    unsigned count, const float* positions, const float* normals, const float* uvs,
    const unsigned* boneIds, const float* weights, unsigned indexCount, const unsigned* indices);
std::unique_ptr<IVertexArrayBackend> CreateInterleaved(
    const float* vertices, unsigned count, const unsigned* indices, unsigned indexCount);
std::unique_ptr<IVertexArrayBackend> CreatePositions2D(
    const float* vertices, unsigned count, const unsigned* indices, unsigned indexCount);
std::unique_ptr<IVertexArrayBackend> CreatePointStream(unsigned capacity, bool instanced);
} // namespace render
} // namespace toy
