#pragma once

#include <cstdint>

namespace toy {

//-------------------------------------------------------------
// AnimFlags
//  再生ごとに指定する演出。次の再生指定で置き換わり、単発再生から次の動作に戻ると解除される。
//  クリップ番号と区別するため、専用のフラグ型で渡す。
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
