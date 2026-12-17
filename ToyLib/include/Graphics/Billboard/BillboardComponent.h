#pragma once

#include "Graphics/VisualComponent.h"

namespace toy {

//======================================================================
// BillboardComponent
//
// ・3D空間に配置される看板型スプライト
// ・常にカメラ方向を向く（Y軸のみ回転）
// ・木、簡易LOD、エフェクトなど
//
// 描画時は GatherRenderItems() でカメラに合わせた姿勢をキューに登録する。
//======================================================================
class BillboardComponent : public VisualComponent
{
public:
    BillboardComponent(class Actor* a,
                       int drawOrder = 200,
                       VisualLayer layer = VisualLayer::Object3D);

    void GatherRenderItems(RenderQueue& out) override;

    // 画像用。TextBillboard は従来どおり照明・霧を使わない。
    enum class Shading { Unlit, SimpleLit };
    void SetShading(Shading shading) { mShading = shading; }
    void SetEnableFog(bool enabled) { mEnableFog = enabled; }

    // マスク有効時は加算合成より優先し、残った画素に深度を書き込む。
    void SetAlphaMask(bool enabled) { mAlphaMask = enabled; }

    void SetScale(float s) { mScale = s; }
    float GetScale() const { return mScale; }

    // Y軸だけ向ける（木など）: true 推奨
    void SetYawOnly(bool v) { mYawOnly = v; }
    bool GetYawOnly() const { return mYawOnly; }

protected:
    // 描画用の姿勢だけを求め、Actor や Collider の回転は変えない。
    Matrix4 BillboardWorld(const Vector3& position, const Vector3& camera) const;

private:
    Shading mShading { Shading::Unlit };
    bool mAlphaMask { false };
    bool mEnableFog { false };
    float mScale { 1.0f };
    bool  mYawOnly { true };
};

} // namespace toy
