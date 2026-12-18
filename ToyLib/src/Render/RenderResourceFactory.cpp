#include "RenderResourceFactory.h"
#include "Render/RenderBackendState.h"
#include "Asset/Geometry/GL/GLVertexArrayBackend.h"
#include "Asset/Geometry/VK/VKVertexArrayBackend.h"
#include "Graphics/Effect/GLParticleBackend.h"
#include "Graphics/Effect/VKParticleBackend.h"
#include "Render/GL/GLTextureGPU.h"
#include "Render/VK/VKTextureGPU.h"

namespace toy::render {
namespace {
template<class Interface, class GL, class VK, class... Args>
std::unique_ptr<Interface> CreateBackend(Args... args)
{
    switch (RenderBackendState::Get().Type())
    {
        case RenderBackendType::OpenGL: return std::make_unique<GL>(args...);
        case RenderBackendType::Vulkan: return std::make_unique<VK>(args...);
        case RenderBackendType::Unknown: return nullptr;
    }
    return nullptr;
}

template<class... Args>
std::unique_ptr<IVertexArrayBackend> CreateGeometry(Args... args)
{
    return CreateBackend<IVertexArrayBackend, GLVertexArrayBackend, VKVertexArrayBackend>(args...);
}
} // namespace

std::unique_ptr<ITextureGPU> CreateTextureGPU()
{
    return CreateBackend<ITextureGPU, GLTextureGPU, VKTextureGPU>();
}

std::unique_ptr<IParticleBackend> CreateParticleBackend(Actor* owner)
{
    return CreateBackend<IParticleBackend, GLParticleBackend, VKParticleBackend>(owner);
}

std::unique_ptr<IVertexArrayBackend> CreateMesh(
    unsigned count, const float* positions, const float* normals, const float* uvs,
    unsigned indexCount, const unsigned* indices)
{
    return CreateGeometry(count, positions, normals, uvs, indexCount, indices);
}

std::unique_ptr<IVertexArrayBackend> CreateSkinnedMesh(
    unsigned count, const float* positions, const float* normals, const float* uvs,
    const unsigned* boneIds, const float* weights, unsigned indexCount, const unsigned* indices)
{
    return CreateGeometry(count, positions, normals, uvs, boneIds, weights, indexCount, indices);
}

std::unique_ptr<IVertexArrayBackend> CreateInterleaved(
    const float* vertices, unsigned count, const unsigned* indices, unsigned indexCount)
{
    return CreateGeometry(vertices, count, indices, indexCount);
}

std::unique_ptr<IVertexArrayBackend> CreatePositions2D(
    const float* vertices, unsigned count, const unsigned* indices, unsigned indexCount)
{
    return CreateGeometry(vertices, count, indices, indexCount, true);
}

std::unique_ptr<IVertexArrayBackend> CreatePointStream(unsigned capacity, bool instanced)
{
    const unsigned indexCapacity = 2 * capacity;
    const auto& backend = RenderBackendState::Get();
    if (backend.IsGL())
    {
        auto stream = std::make_unique<GLVertexArrayBackend>(nullptr, capacity, nullptr, indexCapacity);
        if (instanced)
            stream->ConfigurePointInstances();
        return stream;
    }
    if (backend.IsVK())
        return std::make_unique<VKVertexArrayBackend>(capacity, indexCapacity);
    return nullptr;
}
} // namespace toy::render
