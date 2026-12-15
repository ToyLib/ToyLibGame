#pragma once

#include "Render/RenderItem.h"

namespace toy {

class VKPipeline;
class VKPipelineLibrary;

// パイプラインの所有権はライブラリにある。name はディスクリプタの取得にも使う。
struct VKResolvedPipeline
{
    const char* name {};
    VKPipeline* pipe {};
};

namespace VKPipelineResolver {

// 実際に実行するパスを使う。item.pass と異なる場合がある。
const char* SelectName(const RenderItem& item, RenderPass pass);
VKResolvedPipeline Resolve(const VKPipelineLibrary& library, const RenderItem& item, RenderPass pass);

} // namespace VKPipelineResolver
} // namespace toy
