#pragma once
#include <optional>

#include <vulkan/vulkan.h>
#include <string>
#include <vector>
#include <cstdint>

namespace toy
{

struct VKDescriptorBindingDesc
{
    uint32_t            binding { 0 };
    VkDescriptorType    type    { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER };
    uint32_t            count   { 1 };
    VkShaderStageFlags  stages  { 0 };
};

struct VKDescriptorSetLayoutDesc
{
    uint32_t set { 0 }; // set index
    std::vector<VKDescriptorBindingDesc> bindings {};
};

struct VKPushConstantDesc
{
    VkShaderStageFlags stages { 0 };
    uint32_t offset           { 0 };
    uint32_t size             { 0 };
};

struct VKPipelineDesc
{
    //==========================================================
    // Blend mode
    //==========================================================
    enum class BlendMode
    {
        Opaque,
        Alpha,
        Additive
    };

    // shader paths (spv)
    std::string vsPath;
    std::string fsPath;

    // fixed states
    bool depthTest  { true };
    bool depthWrite { true };

    // 不透明、アルファ合成、加算合成を切り替える。
    BlendMode blendMode { BlendMode::Opaque };

    VkCullModeFlags cullMode { VK_CULL_MODE_BACK_BIT };

    // 投影やビューポートによる上下反転を考慮し、カリングで残す面の頂点順を指定する。
    VkFrontFace frontFace { VK_FRONT_FACE_COUNTER_CLOCKWISE };

    //==========================================================
    // Primitive topology
    //  - 通常メッシュ/Quad : TRIANGLE_LIST
    //  - Debug wire/line   : LINE_LIST
    //==========================================================
    VkPrimitiveTopology topology { VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };

    //==========================================================
    // Subpass compatibility
    //  - swapchain pass: 1 (color + depth)
    //  - shadow pass   : 0 (depth only)
    //==========================================================
    uint32_t colorAttachmentCount { 1 };

    //==========================================================
    // Depth bias (shadow acne 対策)
    //  - pipeline bake (non-dynamic)
    //==========================================================
    bool  depthBiasEnable         { false };
    float depthBiasConstantFactor { 0.0f };
    float depthBiasClamp          { 0.0f };
    float depthBiasSlopeFactor    { 0.0f };

    enum class VertexLayout
    {
        Sprite_Pos3Nrm3Uv2, // 8 floats interleaved (32 bytes)
        Mesh_Pos3Nrm3Uv2,   // same as sprite for now
        Skinned_Pos3Nrm3Uv2_Bone4U32_Weight4, // 64 bytes
        Vec2_Pos2,          // 2 floats interleaved (8 bytes)
        PointCloud,
        Particle_Pos3Uv2_InstPos3Life1,

        // 同じ頂点バッファからシェーダーが参照する属性だけを取り出す。
        Mesh_Pos3,                       // stride 32, location 0
        Mesh_Pos3Uv2,                    // stride 32, locations 0, 2
        Skinned_Pos3_Bone4U32_Weight4    // stride 64, locations 0, 3, 4
    };

    VertexLayout layout { VertexLayout::Sprite_Pos3Nrm3Uv2 };

    // パイプラインごとに Push Descriptor を使えるのは最大 1 セット。
    std::optional<uint32_t> pushDescriptorSet;

    // pipeline layout (Desc-driven)
    std::vector<VKDescriptorSetLayoutDesc> setLayouts {};
    std::vector<VKPushConstantDesc>        pushConstants {};
};

struct VKRenderingFormats
{
    VkFormat color;
    VkFormat depth;
    bool Valid() const { return color != VK_FORMAT_UNDEFINED || depth != VK_FORMAT_UNDEFINED; }
};

class VKPipeline
{
public:
    VKPipeline() = default;
    ~VKPipeline();

    VKPipeline(const VKPipeline&) = delete;
    VKPipeline& operator=(const VKPipeline&) = delete;

    bool Create(VkDevice device,
                VKRenderingFormats formats,
                VkExtent2D extent,
                const VKPipelineDesc& desc);

    void Destroy();

    bool IsValid() const { return mPipeline != VK_NULL_HANDLE; }

    VkPipeline       GetPipeline()       const { return mPipeline; }
    VkPipelineLayout GetPipelineLayout() const { return mLayout;   }

    void Bind(VkCommandBuffer cmd) const;

    //==============================================================
    // DescriptorSetLayout access
    //==============================================================
    VkDescriptorSetLayout GetSetLayout(uint32_t setIndex) const
    {
        if (setIndex >= (uint32_t)mSetLayouts.size())
        {
            return VK_NULL_HANDLE;
        }
        return mSetLayouts[setIndex];
    }

    uint32_t GetSetLayoutCount() const
    {
        return (uint32_t)mSetLayouts.size();
    }

private:
    VkDevice         mDevice   { VK_NULL_HANDLE };
    VkPipeline       mPipeline { VK_NULL_HANDLE };
    VkPipelineLayout mLayout   { VK_NULL_HANDLE };

    std::vector<VkDescriptorSetLayout> mSetLayouts {};

private:
    static void BuildVertexInput(VKPipelineDesc::VertexLayout layout,
                                 std::vector<VkVertexInputBindingDescription>& outBindings,
                                 std::vector<VkVertexInputAttributeDescription>& outAttrs);

    static VkShaderModule LoadShaderModule(VkDevice device, const std::string& spvPath);

    bool CreateDescriptorSetLayouts(const VKPipelineDesc& desc);
};

} // namespace toy
