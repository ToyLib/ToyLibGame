#include "ShaderReflection.h"
#if TOY_REFLECT_ENABLED
#include "Utils/Log.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>

namespace toy::reflection
{
using std::to_string;

static std::string Difference(const std::string& field, uint32_t shader, uint32_t host)
{
    return field + " shader=" + to_string(shader) + " host=" + to_string(host);
}

// Both stages must satisfy the same layout. Extra bindings and stage bits are legal.
std::string Validate(const Module& m, VkShaderStageFlagBits stage,
                     const std::vector<VKDescriptorSetLayoutDesc>& sets,
                     const std::vector<VKPushConstantDesc>& ranges, uint32_t localX)
{
    if (stage != m.stage) return Difference("stage", m.stage, stage);
    for (const auto& b : m.bindings)
    {
        const auto key = "set=" + to_string(b.set) + " binding=" + to_string(b.binding);
        const VKDescriptorBindingDesc* host = nullptr;
        for (const auto& set : sets)
            if (set.set == b.set)
                for (const auto& entry : set.bindings)
                    if (entry.binding == b.binding) host = &entry;
        if (!host) return key + " missing in host";
        if (!b.count) return key + " unsupported runtime descriptor array";
        auto type = host->type;
        if (type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC) type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        if (type == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC) type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        if (type != b.type) return Difference(key+" type", b.type, host->type);
        if (host->count < b.count) return Difference(key+" count", b.count, host->count);
        if (!(host->stages & stage)) return Difference(key+" stages", stage, host->stages);
    }
    for (const auto& push : m.pushes)
    {
        for (const auto& c : push.children)
        {
            const uint64_t end = uint64_t(c.offset) + c.size;
            std::string available;
            bool covered = false;
            for (const auto& r : ranges)
            {
                if (!(r.stages & stage)) continue;
                available += " " + to_string(r.offset) + "+" + to_string(r.size);
                covered |= r.offset <= c.offset && end <= uint64_t(r.offset) + r.size;
            }
            if (!covered) return "push " + c.name + " shader=" + to_string(c.offset) + "+" +
                to_string(c.size) + " host=" + (available.empty() ? "none" : available);
        }
    }
    if (stage == VK_SHADER_STAGE_COMPUTE_BIT)
    {
        const uint32_t expected[] = {localX, 1, 1};
        for (int i = 0; i < 3; ++i)
        {
            if (m.local[i] == UINT32_MAX) return "unsupported specialized local size";
            if (!m.local[i] || (localX && m.local[i] != expected[i]))
                return Difference("local size axis " + to_string(i), m.local[i], expected[i]);
        }
    }
    return {};
}

bool Check(const std::string& path, std::span<const uint8_t> bytes, VkShaderStageFlagBits stage,
           const std::vector<VKDescriptorSetLayoutDesc>& sets,
           const std::vector<VKPushConstantDesc>& ranges, uint32_t localX)
{
    Module m;
    std::string error;
    const auto file = std::filesystem::path(path).filename().string();
    if (Parse(bytes, m, error))
    {
        if (const char* flag = std::getenv("TOY_DUMP_SHADER_REFLECTION"); flag && std::string_view(flag) == "1")
            std::fprintf(stderr, "[ShaderReflection] %s %s\n", file.c_str(), Dump(m).c_str());
        error = Validate(m, stage, sets, ranges, localX);
    }
    if (error.empty()) return true;
    toy::LogError("[ShaderReflection] %s stage=%u %s", file.c_str(), unsigned(stage), error.c_str());
    return false;
}
}
#endif
