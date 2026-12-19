#pragma once

#include "Render/VK/Pipeline/VKPipeline.h"

namespace toy::vkutil
{
// Graphics と Compute で共通のレイアウトを作る。layout は未作成、handles は空の状態で渡す。
// 成功したセットから順に handles に格納するため、途中で失敗しても呼び出し側が
// DestroyPipelineLayout で作成済みのハンドルをまとめて解放する。
bool CreatePipelineLayout(VkDevice device, const std::vector<VKDescriptorSetLayoutDesc>& sets,
                          std::optional<uint32_t> pushSet, const std::vector<VKPushConstantDesc>& constants,
                          VkPipelineLayout& layout, std::vector<VkDescriptorSetLayout>& handles);

// パイプライン本体の破棄後に呼ぶ。解放後は layout と handles を初期状態に戻す。
void DestroyPipelineLayout(VkDevice device, VkPipelineLayout& layout,
                           std::vector<VkDescriptorSetLayout>& handles);
}
