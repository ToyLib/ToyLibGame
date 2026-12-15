// Render/RenderEnums.h
#pragma once

namespace toy {

enum class RenderPass
{
    World,
    UI,
    Shadow,
    Debug,
};

enum class PrimitiveTopology
{
    Triangles,
    Lines,
};

enum class BlendMode
{
    Opaque,
    Alpha,
    Additive,
};

// 描画から除外する面。両面を描く場合は None を指定する。
enum class CullMode
{
    None,
    Back,
    Front,
};

// 頂点の並びから表面を判定する向き。CCW は反時計回り、CW は時計回り。
enum class FrontFace
{
    CCW,
    CW,
};

} // namespace toy
