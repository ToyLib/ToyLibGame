//======================================================================
// Render/VK/Pipeline/VKPipelineLibrary.h
//======================================================================
#pragma once

#include "Render/VK/Pipeline/VKPipeline.h"

#include <unordered_map>
#include <memory>
#include <string>

namespace toy
{

class VKPipelineLibrary
{
public:
    // 同名のパイプラインがある場合、新しいパイプラインの作成に成功してから置き換える。
    bool CreatePipeline(const std::string& name,
                        VkDevice device,
                        VKRenderingFormats formats,
                        VkExtent2D extent,
                        const VKPipelineDesc& desc);

    VKPipeline* Get(const std::string& name) const;

    void DestroyAll();

private:
    std::unordered_map<std::string, std::shared_ptr<VKPipeline>> mMap;
};

} // namespace toy
