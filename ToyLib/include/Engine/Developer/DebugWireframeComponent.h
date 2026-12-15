#pragma once

#include "Graphics/Mesh/WireframeComponent.h"

namespace toy {

//======================================================================
// DebugWireframeComponent
//----------------------------------------------------------------------
// ・デバッグ用途専用のワイヤーフレーム描画コンポーネント
// ・WireframeComponent を継承し、デバッグ表示用の描画順とレイヤーを既定値にする。
// ・さらに「表示フラグ(GetVisibleDebugWire) がONの時だけ描画する」
//   という旧挙動を、新パスでは GatherRenderItems() 側で再現する
//======================================================================
class DebugWireframeComponent : public WireframeComponent
{
public:
    DebugWireframeComponent(
        class Actor* owner,
        int drawOrder = 1000,
        VisualLayer layer = VisualLayer::Effect3D
    );

    //==============================================================
    // GatherRenderItems（新パス）
    // 旧Draw()のガード（GetVisibleDebugWire）をここへ移植し、
    // OKなら基底 WireframeComponent の GatherRenderItems に委譲する
    //==============================================================
    void GatherRenderItems(RenderQueue& queue) override;
};

} // namespace toy
