#pragma once

#include "Render/VK/Pipeline/VKPipeline.h"
#include "Render/VK/Pipeline/VKComputePipeline.h"
#include <string>

namespace toy
{

//=============================================================================
// VKPipelinePresets
//   描画用途ごとにシェーダーとパイプラインの設定を組み合わせる。
//   base にはコンパイル済みのシェーダーを格納したディレクトリを指定する。
//=============================================================================
namespace VKPipelinePresets
{
    VKPipelineDesc MakeSprite(const std::string& base);
    VKPipelineDesc MakeUnlitQuad(const std::string& base);
    VKPipelineDesc MakeUnlitWire(const std::string& base);

    VKPipelineDesc MakeSkyDome(const std::string& base);

    VKPipelineDesc MakeOcean(const std::string& base);
    VKPipelineDesc MakeMesh(const std::string& base);
    VKPipelineDesc MakeSkinnedMesh(const std::string& base);

    VKPipelineDesc MakeShadowMesh(const std::string& base);
    VKPipelineDesc MakeShadowSkinnedMesh(const std::string& base);

    VKPipelineDesc MakeWeatherOverlay(const std::string& base);
    VKPipelineDesc MakeWeatherOverlayAdd(const std::string& base);

    VKPipelineDesc MakeFade(const std::string& base);

    VKPipelineDesc MakeRenderSurface(const std::string& base);

    VKPipelineDesc MakePostEffect(const std::string& base);

// Particle
    VKPipelineDesc MakePointCloud(const std::string& base);
    VKPipelineDesc MakeParticle(const std::string& base);

    inline constexpr uint32_t ParticleGroupSize = 64;
    VKComputePipelineDesc MakeParticleUpdateCompute(const std::string& base);
}

} // namespace toy
