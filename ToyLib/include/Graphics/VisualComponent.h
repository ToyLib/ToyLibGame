#pragma once

#include "Render/VisualLayer.h"
#include "Engine/Core/Component.h"
#include "Asset/Material/Texture.h"
#include <memory>

namespace toy {

class Shader;
class LightingManager;
class VertexArray;

// 新方式のキュー（まだ無くてもビルド通すため forward）
struct RenderItem;
class RenderQueue;

//----------------------------------------------------------------------
// VisualComponent (Transitional)
//  - 旧: Draw() で直接描画（GL直叩き）
//  - 新: GatherRenderItems() で RenderItem を提出
//----------------------------------------------------------------------
class VisualComponent : public Component
{
public:
    VisualComponent(class Actor* owner, int drawOrder, VisualLayer layer = VisualLayer::Effect3D);
    virtual ~VisualComponent();

    //========================
    // 新方式（段階導入）
    //========================
    // Resolve lazy resources before the upload cutoff. Do not change visual registration here.
    virtual void PrepareFrameResources() {}
    virtual void GatherRenderItems(RenderQueue& out) {}
    virtual void GatherShadowItems(RenderQueue& out) {} // 影を落とす描画要素だけが実装する。

    //========================
    // 共通状態
    //========================
    virtual void SetTexture(std::shared_ptr<class Texture> tex) { mTexture = tex; }
    std::shared_ptr<class Texture> GetTexture() const { return mTexture; }

    void SetVisible(bool v) { mIsVisible = v; }
    bool IsVisible() const { return mIsVisible; }

    // 描画時に自前のアルファへ掛ける倍率（UI 画面全体のフェード等で使う）
    // ・SpriteComponent / NineSliceSpriteComponent が対応
    void  SetAlphaMultiplier(float m) { mAlphaMultiplier = Math::Clamp(m, 0.0f, 1.0f); }
    float GetAlphaMultiplier() const  { return mAlphaMultiplier; }

    void SetBlendAdd(bool b) { mIsBlendAdd = b; }
    bool IsBlendAdd() const { return mIsBlendAdd; }

    void SetLayer(VisualLayer layer) { mLayer = layer; }
    VisualLayer GetLayer() const { return mLayer; }

    int  GetDrawOrder() const { return mDrawOrder + mOrderOffset; }
    void SetDrawOrder(int order) { mDrawOrder = order; }

    //void SetShader(std::shared_ptr<class Shader> shader) { mShader = shader; }
    void SetLightingManager(std::shared_ptr<LightingManager> light) { mLightingManager = light; }

    bool GetEnableShadow() const { return mEnableShadow; }
    void SetEnableShadow(const bool b) { mEnableShadow = b; }

    // 表示範囲が物理判定と異なる場合は派生側で上書きする。未確定なら false。
    virtual bool GetCullingBounds(struct Cube& bounds) const;
    void SetDisableFrustumCulling(bool b) { mDisableFrustumCulling = b; }
    bool GetDisableFrustumCulling() const { return mDisableFrustumCulling; }

protected:
    // 旧方式で使っているもの（Sprite/Meshが依存してるので当面残す）
    std::shared_ptr<class Texture>         mTexture;
    std::string mPipelineName;
    
    std::shared_ptr<class LightingManager> mLightingManager;
    std::shared_ptr<class VertexArray>     mVertexArray;

    bool        mIsVisible { true };
    bool        mIsBlendAdd { false };
    float       mAlphaMultiplier { 1.0f };
    VisualLayer mLayer {};
    int         mDrawOrder {};
    friend class UIScreen;
    int mOrderOffset{};

    bool        mEnableShadow { false };
    bool        mDisableFrustumCulling { false };
};

} // namespace toy
