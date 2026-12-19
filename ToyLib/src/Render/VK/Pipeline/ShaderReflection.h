#pragma once

#if (defined(DEBUG) && DEBUG) || defined(TOY_SHADER_REFLECTION)
#define TOY_REFLECT_ENABLED 1
#include <vulkan/vulkan.h>
#include "Render/VK/Pipeline/VKComputePipeline.h"
#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace toy::reflection
{
struct Member
{
    std::string name;
    uint32_t offset, size, stride, matrixStride;
    bool rowMajor;
    std::vector<Member> children;
};
struct Binding
{
    uint32_t set, binding, count;
    VkDescriptorType type;
    Member block;
};
struct Input { uint32_t location; VkFormat format; };
struct Module
{
    VkShaderStageFlagBits stage{};
    std::array<uint32_t, 3> local{};
    std::vector<Binding> bindings;
    std::vector<Input> inputs;
    std::vector<Member> pushes;
};

bool Parse(std::span<const uint8_t> bytes, Module& result, std::string& error);
std::string Validate(const Module& m, VkShaderStageFlagBits stage,
                     const std::vector<VKDescriptorSetLayoutDesc>& sets,
                     const std::vector<VKPushConstantDesc>& ranges, uint32_t localX = 0);
using Attributes = std::span<const VkVertexInputAttributeDescription>;
std::string ValidateLayout(const Module& m, std::string_view file, Attributes attrs);
bool Check(const std::string& path, std::span<const uint8_t> bytes, VkShaderStageFlagBits stage,
           const std::vector<VKDescriptorSetLayoutDesc>& sets,
           const std::vector<VKPushConstantDesc>& ranges, uint32_t localX = 0,
           Attributes attrs = {});
std::string Dump(const Module& module);
}
#else
#define TOY_REFLECT_ENABLED 0
#endif
