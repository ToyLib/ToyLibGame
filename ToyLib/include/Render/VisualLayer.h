#pragma once

namespace toy {
//==============================================================================
// VisualLayer
//  描画項目を背景、空、ワールド、画面効果、UI などに振り分けるための分類。
//==============================================================================
enum class VisualLayer
{
    Background2D,
    Sky,
    Object3D,
    Effect3D,
    OverlayScreen,
    Object2D,
    UI,
};

}
