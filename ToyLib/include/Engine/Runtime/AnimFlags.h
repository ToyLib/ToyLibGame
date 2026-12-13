#pragma once

#include <cstdint>

namespace toy {

//-------------------------------------------------------------
// AnimFlags
//  - 再生呼び出しに添える演出指定。次の再生呼び出しで上書きされ、
//    PlayOnce が終わって次のモーションへ移ると消える
//  - bool ではなく専用の型にして、clip 番号との取り違えを防ぐ
//-------------------------------------------------------------
enum class AnimFlags : uint32_t
{
    None  = 0,
    Trail = 1u << 0, // 残像
};

constexpr AnimFlags operator|(AnimFlags a, AnimFlags b)
{
    return static_cast<AnimFlags>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

constexpr bool HasFlag(AnimFlags flags, AnimFlags bit)
{
    return (static_cast<uint32_t>(flags) & static_cast<uint32_t>(bit)) != 0;
}

} // namespace toy
