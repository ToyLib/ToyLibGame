#include "VKPipelineResolver.h"
#include "Render/VK/Pipeline/VKPipelineLibrary.h"

namespace toy::VKPipelineResolver {

// 描画先のパスを優先する。同じメッシュでも影生成時は深度用のパイプラインを選ぶ。
const char* SelectName(const RenderItem& item, RenderPass pass)
{
    if (pass == RenderPass::Shadow)
    {
        switch (item.type)
        {
        case RenderItemType::Mesh:        return "ShadowMesh";
        case RenderItemType::SkinnedMesh: return "ShadowSkinned";
        default:                          return nullptr;
        }
    }

    const bool ccw = item.frontFace == FrontFace::CCW;
    const bool additive = item.blend == BlendMode::Additive;
    switch (item.type)
    {
    case RenderItemType::Sprite:
        return additive ? "Sprite_Add" : "Sprite";
    case RenderItemType::Mesh:
        if (item.cull == CullMode::None) return "Mesh_NoCull";
        return ccw ? "Mesh" : "Mesh_CW";
    case RenderItemType::SkinnedMesh:
        if (additive && !item.depthWrite)
        {
            return "SkinnedMesh_Add";
        }
        if (item.blend == BlendMode::Alpha)
        {
            return ccw ? "SkinnedMesh_Alpha" : "SkinnedMesh_Alpha_CW";
        }
        return ccw ? "SkinnedMesh" : "SkinnedMesh_CW";
    case RenderItemType::UnlitMesh:
        if (item.cull == CullMode::Back)
        {
            return item.depthWrite ? "UnlitMesh_CullBack_DepthWrite" : "UnlitMesh_CullBack";
        }
        return item.depthWrite ? "UnlitMesh_DepthWrite" : "UnlitQuad";
    case RenderItemType::UnlitQuad:
        if (item.depthWrite && item.blend == BlendMode::Opaque)
            return "UnlitQuad_Mask";
        return additive ? "UnlitQuad_Add" : "UnlitQuad";
    case RenderItemType::Ocean:
        return "Ocean";
    case RenderItemType::SkyDome:
        return "SkyDome";
    case RenderItemType::Overlay:
        return additive ? "WeatherOverlayAdd" : "WeatherOverlay";
    case RenderItemType::Surface:
        return "RenderSurface";
    case RenderItemType::Debug:
        return item.depthWrite ? "UnlitWire" : "UnlitWire_NoDepthWrite";
    case RenderItemType::PointCloud:
        return "PointCloud";
    case RenderItemType::Particle:
        return additive ? "Particle" : "Particle_Alpha";
    }
    return nullptr;
}

VKResolvedPipeline Resolve(const VKPipelineLibrary& library, const RenderItem& item, RenderPass pass)
{
    const char* name = SelectName(item, pass);
    if (!name)
    {
        return {};
    }

    auto* pipe = library.Get(name);
    if (pipe && pipe->IsValid())
    {
        return {name, pipe};
    }

    // 通常描画のスキンメッシュだけは基本パイプラインで代替できる。
    if (pass != RenderPass::Shadow && item.type == RenderItemType::SkinnedMesh)
    {
        name = "SkinnedMesh";
        pipe = library.Get(name);
        if (pipe && pipe->IsValid())
        {
            return {name, pipe};
        }
    }
    return {};
}

} // namespace toy::VKPipelineResolver
