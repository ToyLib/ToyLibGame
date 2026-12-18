//======================================================================
// Render/VK/Pipeline/VKPipelineLibrary.cpp
//======================================================================
#include "Utils/Log.h"
#include "Render/VK/Pipeline/VKPipelineLibrary.h"

namespace toy
{

bool VKPipelineLibrary::CreatePipeline(const std::string& name,
                                       VkDevice device,
                                       VKRenderingFormats formats,
                                       VkExtent2D extent,
                                       const VKPipelineDesc& desc)
{
    if (name.empty())
    {
        return false;
    }
    if (!device || !formats.Valid() || extent.width == 0 || extent.height == 0)
    {
        toy::LogError("[VKPipelineLibrary] CreatePipeline invalid args: %s", name.c_str());
        return false;
    }

    // ------------------------------------------------------------
    // 新しいパイプラインを先に作成し、失敗時は同名の既存パイプラインを維持する。
    auto fresh = std::make_shared<VKPipeline>();
    if (!fresh->Create(device, formats, extent, desc))
    {
        toy::LogError("[VKPipelineLibrary] CreatePipeline failed: %s", name.c_str());
        return false;
    }

    // 既存があれば明示破棄（dtorでも行うが、意図を明確に）
    if (auto it = mMap.find(name); it != mMap.end())
    {
        if (it->second)
        {
            it->second->Destroy();
        }
    }

    mMap[name] = fresh;
    return true;
}

VKPipeline* VKPipelineLibrary::Get(const std::string& name) const
{
    auto it = mMap.find(name);
    if (it == mMap.end())
    {
        return nullptr;
    }
    return it->second.get();
}

void VKPipelineLibrary::DestroyAll()
{
    for (auto& kv : mMap)
    {
        if (kv.second)
        {
            kv.second->Destroy();
        }
    }
    mMap.clear();
}

} // namespace toy
