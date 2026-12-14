#pragma once

//==============================================================================
// IRenderer.h
//  - Renderer core interface
//  - Frame collection (BuildFrameQueues) + bucketed passes
//  - Shadow / World / Overlay / UI / Post / Fade
//==============================================================================

// Engine / Utils
#include "Utils/MathUtil.h"

// Render
#include "Render/PostEffect.h"
#include "Render/RenderQueue.h"
#include "Render/UIScaleInfo.h"
#include "Render/VisualLayer.h"


// SDL
#include <SDL3/SDL.h>

// Std
#include <algorithm>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace toy
{

//==============================================================================
// ScreenProjectResult
//  - WorldToScreen() の結果
//==============================================================================
struct ScreenProjectResult
{
    bool    visible;        // 画面内に投影されているか
    Vector2 screen;         // スクリーン座標（0〜width / 0〜height）
    Vector2 virtualScreen;  // 仮想スクリーン座標
    float   depth;          // 深度（0〜1）
};

//==============================================================================
// SceneCaptureRequest
//  - Draw() 前に積んでおき、RenderTarget へ描画する要求
//==============================================================================
struct SceneCaptureRequest
{
    std::shared_ptr<class IRenderTarget> rt;

    Matrix4 view { Matrix4::Identity };
    Matrix4 proj { Matrix4::Identity };

    bool drawUI { false };

    // 将来拡張
    bool drawSky     { true };
    bool drawWorld   { true };
    bool drawOverlay { false }; // まず false 推奨
};

// シャドウカスケード数（GL/VK 共通）。IRenderer::kShadowCascadeCount と同じ値を保つこと。
constexpr int kShadowCascadeCountMax = 2;

//==============================================================================
// FrameBuckets
//  - mFrame.items の index を用途別に分類したもの
//==============================================================================
struct FrameBuckets
{
    // World
    std::vector<uint32_t> worldOpaque;
    std::vector<uint32_t> worldTransparent;
    std::vector<uint32_t> effectPre;
    std::vector<uint32_t> effectOverlay;

    // Other passes
    std::vector<uint32_t> sky;
    std::vector<uint32_t> overlayScreen;
    std::vector<uint32_t> ui;

    // Shadow caster (RenderPass::Shadow) — カスケードごとに分離
    //  （各カスケードのライト視錐台と交差する item だけをそのカスケードへ積む）
    std::vector<uint32_t> shadowCaster[kShadowCascadeCountMax];

    void Clear()
    {
        worldOpaque.clear();
        worldTransparent.clear();
        effectPre.clear();
        effectOverlay.clear();
        sky.clear();
        overlayScreen.clear();
        ui.clear();
        for (auto& b : shadowCaster)
        {
            b.clear();
        }
    }
};

//==============================================================================
// DebugInfo
//==============================================================================
struct DebugInfo
{
    unsigned int drawCallCount {};
};

//==============================================================================
// Renderer
//==============================================================================
class IRenderer
{
public:
    IRenderer();
    virtual ~IRenderer();
    
    const std::string GetDeviceName() const { return mDeviceName; }

    //--------------------------------------------------------------------------
    // Initialize / Shutdown
    //--------------------------------------------------------------------------

    virtual bool Initialize(const class Application* app) { return false; }
    virtual void Shutdown() {};
    virtual void WaitIdle() {};

    //--------------------------------------------------------------------------
    // Main draw
    //--------------------------------------------------------------------------

    void Draw(class ImGuiSystem* gui = nullptr);

    // ゲーム内ツール用。ImGuiSystem が対象のコンテキストを選択して呼ぶ。
    virtual bool InitImGui() { return false; }
    virtual void BeginImGuiFrame() {}
    virtual void DrawImGui() {}
    virtual void ShutdownImGui() {}

    // Uploads into a renderer-owned slot valid through the current frame.
    class VertexArray* UploadPolyline(std::span<const Vector3> points, bool closed);
    virtual void DrawToRenderTarget(const struct SceneCaptureRequest& req) {};

    //--------------------------------------------------------------------------
    // Clear / Debug
    //--------------------------------------------------------------------------

    virtual void SetClearColor(const Vector3& color);
    const Vector3& GetClearColor() const { return mClearColor; }

    void SetWireColor(const Vector3& color) { mWireColor = color; }
    const Vector3& GetWireColor() const { return mWireColor; }
    const Vector3& GetOBBColor() const { return mOBBColor; }
    // F4で表示するコライダーのうち、攻撃判定（C_HITBOX）の色。
    const Vector3& GetAttackColliderColor() const { return mAttackColliderColor; }

    void AddDrawCall() { ++mDebugActiveScreen->drawCallCount; }
    unsigned int GetDrawCallCount() const { return mDebugOnScreen.drawCallCount; }
    unsigned int GetRTTDrawCallCount() const { return mDebugRTT.drawCallCount; }

    // BeginFrame()内でGPU/Vsync待ちに費やした時間(ms)。
    // Application側でRenderTimeMsからこの時間を差し引くことで、
    // Vsync待ちを含まない実描画コストを算出できる。
    float GetFrameWaitTimeMs() const { return mFrameWaitTimeMs; }
    
    //--------------------------------------------------------------------------
    // Vsync
    //--------------------------------------------------------------------------
    virtual void SetVSync(bool enable) { mVSync = enable; }
    bool IsVSyncEnavle() const { return mVSync; }

    //--------------------------------------------------------------------------
    // Camera / View
    //--------------------------------------------------------------------------

    void SetViewMatrix(const Matrix4& view)
    {
        mViewMatrix = view;
        mInvView    = view;
        mInvView.Invert();
        mViewProjMatrix = mViewMatrix * mProjectionMatrix;
    }

    Matrix4 GetViewMatrix() const { return mViewMatrix; }
    Matrix4 GetInvViewMatrix() const { return mInvView; }

    Matrix4 GetProjectionMatrix() const { return mProjectionMatrix; }

    void SetProjectionMatrix(const Matrix4& mat)
    {
        mProjectionMatrix = mat;
        mViewProjMatrix   = mViewMatrix * mProjectionMatrix;
    }

    Matrix4 GetViewProjMatrix() const { return mViewProjMatrix; }

    float GetPerspectiveFov() const { return mPerspectiveFOV; }
    void SetPerspectiveFov(float f) { mPerspectiveFOV = f; }

    Vector3 GetCameraPosition() const
    {
        return mInvView.GetTranslation();
    }
    
    const std::string GetShaderPath() const { return mShaderPath; }

    //--------------------------------------------------------------------------
    // Screen / UI
    //--------------------------------------------------------------------------

    float GetScreenWidth()  const { return mScreenWidth; }
    float GetScreenHeight() const { return mScreenHeight; }

    float GetVirtualWidth()  const { return mVirtualWidth; }
    float GetVirtualHeight() const { return mVirtualHeight; }

    void SetVirtualResolution(float w, float h);
    UIScaleInfo GetUIScaleInfo() const;

    float GetWindowDisplayScale() const { return mWindowDisplayScale; }
    virtual void OnWindowResized(int pixelW, int pixelH) {};

    //--------------------------------------------------------------------------
    // Scene capture request
    //--------------------------------------------------------------------------

    virtual std::shared_ptr<class IRenderTarget>  CreateRenderTarget() { return nullptr; }
    void RequestSceneCapture(const SceneCaptureRequest& req);

    //--------------------------------------------------------------------------
    // VisualComponent management
    //--------------------------------------------------------------------------

    void AddVisualComp(class VisualComponent* comp);
    void RemoveVisualComp(class VisualComponent* comp);

    //--------------------------------------------------------------------------
    // Resources / helpers
    //--------------------------------------------------------------------------

    virtual void UnloadData() {};

    std::shared_ptr<class LightingManager> GetLightingManager() const
    {
        return mLightingManager;
    }

    //--------------------------------------------------------------------------
    // Shadow mapping (CSM)
    //--------------------------------------------------------------------------

    // GL 固有リソース → GLRenderer でオーバーライド。VK は Identity を返す。
    virtual Matrix4 GetLightSpaceMatrix(int /*cascadeIndex*/) const
    {
        return Matrix4::Identity;
    }

    // GL 固有リソース → GLRenderer でオーバーライド。VK は nullptr を返す。
    virtual std::shared_ptr<class Texture> GetShadowMapTexture(int /*cascadeIndex*/) const
    {
        return nullptr;
    }

    float GetCascadeSplit0() const { return mCascadeSplit0; }
    void SetCascadeSplit0(float f) { mCascadeSplit0 = f; }

    float GetCascadeBlend() const { return mCascadeBlend; }
    void SetCascadeBlend(float f) { mCascadeBlend = f; }
    
    float GetShadowBias() const { return mShadowBias; }
    void SetShadowBias(float f) { mShadowBias = f; }
    
    float GetEnableShadow() const { return mEnableShadow; }
    void SetEnableShadow(const bool b) { mEnableShadow = b; }

    //--------------------------------------------------------------------------
    // Common geometry
    //--------------------------------------------------------------------------

    std::shared_ptr<class VertexArray> GetSpriteQuad() const
    {
        return mSpriteQuad;
    }

    std::shared_ptr<class VertexArray> GetFullScreenQuad() const
    {
        return mFullScreenQuad;
    }

    std::shared_ptr<class VertexArray> GetSurfaceQuad() const
    {
        return mSurfaceQuad;
    }

    //--------------------------------------------------------------------------
    // Text / 2D helper
    //--------------------------------------------------------------------------

    std::shared_ptr<class Texture> CreateTextTexture(
        const std::string& text,
        const Vector3& color,
        std::shared_ptr<class TextFont> font);

    ScreenProjectResult WorldToScreen(const Vector3& worldPos) const;

    //--------------------------------------------------------------------------
    // Post effect
    //--------------------------------------------------------------------------

    void SetPostEffect(const PostEffectDesc& desc) { mPost = desc; }
    const PostEffectDesc& GetPostEffect() const { return mPost; }

    //--------------------------------------------------------------------------
    // Fade
    //--------------------------------------------------------------------------

    void SetFade(float alpha, const Vector3& color = Vector3(0,0,0))
    {
        mFadeAlpha  = std::clamp(alpha, 0.0f, 1.0f);
        mFadeColor  = color;
        mEnableFade = (mFadeAlpha > 0.0f);
    }

    //--------------------------------------------------------------------------
    // Handle conversion
    //--------------------------------------------------------------------------

    GeometryHandle GetSpriteQuadHandle() const;
    GeometryHandle GetSurfaceQuadHandle() const;

    virtual PipelineHandle GetPipelineHandle(const std::string& name) = 0;
    TextureHandle  ToHandle(const std::shared_ptr<Texture>& tex) const;
    MaterialHandle ToHandle(const std::shared_ptr<Material>& mat) const;
    
    
    const SpritePayload& GetSpritePayload(uint32_t idx) const
    {
        return mRenderQueue.GetSpritePayload(idx);
    }
    const UnlitQuadPayload& GetUnlitQuadPayload(uint32_t idx) const
    {
        return mRenderQueue.GetUnlitQuadPayload(idx);
    }
    const DebugPayload& GetDebugPayload(uint32_t idx) const
    {
        return mRenderQueue.GetDebugPayload(idx);
    }
    const SurfacePayload& GetSurfacePayload(uint32_t idx) const
    {
        return mRenderQueue.GetSurfacePayload(idx);
    }
    const ParticlePayload& GetParticlePayload(uint32_t idx) const
    {
        return mRenderQueue.GetParticlePayload(idx);
    }
    const OverlayPayload& GetOverlayPayload(uint32_t idx) const
    {
        return mRenderQueue.GetOverlayPayload(idx);
    }
    const SkyDomePayload& GetSkyDomePayload(uint32_t idx) const
    {
        return mRenderQueue.GetSkyDomePayload(idx);
    }
    const SkinnedMeshPayload& GetSkinnedMeshPayload(uint32_t idx) const
    {
        return mRenderQueue.GetSkinnedMeshPayload(idx);
    }
    const MeshPayload& GetMeshPayload(uint32_t idx) const
    {
        return mRenderQueue.GetMeshPayload(idx);
    }

    
protected:
    SDL_Window*   mWindow             { nullptr };
    
    std::string mDeviceName;

    //--------------------------------------------------------------------------
    //--------------------------------------------------------------------------


    float         mWindowDisplayScale { 1.0f };

    //--------------------------------------------------------------------------
    // Screen / Camera
    //--------------------------------------------------------------------------

    float   mScreenWidth   {};
    float   mScreenHeight  {};
    float   mVirtualWidth  {};
    float   mVirtualHeight {};

    float   mPerspectiveFOV { 45.0f };

    Matrix4 mViewMatrix       {};
    Matrix4 mInvView          {};
    Matrix4 mProjectionMatrix {};
    Matrix4 mViewProjMatrix   {};
    
    bool mVSync         { true };

    //--------------------------------------------------------------------------
    // Debug / Colors
    //--------------------------------------------------------------------------

    Vector3 mClearColor { Vector3(0.2f, 0.5f, 0.8f) };
    Vector3 mWireColor  { Vector3(1.0f, 1.0f, 1.0f) };
    Vector3 mOBBColor   { Vector3(1.0f, 1.0f, 1.0f) };
    // 既定値は ToyKit Character Designer の Attack ガイドと同じ色。
    Vector3 mAttackColliderColor { Vector3(1.0f, 112.0f / 255.0f, 86.0f / 255.0f) };

    DebugInfo  mDebugOnScreen {};
    DebugInfo  mDebugRTT {};
    DebugInfo* mDebugActiveScreen = &mDebugOnScreen;

    float mFrameWaitTimeMs { 0.0f };

    void ChangeDebugOnScreen() { mDebugActiveScreen = &mDebugOnScreen; }
    void ChangeDebugRTT()      { mDebugActiveScreen = &mDebugRTT; }
    void ResetDebugCounter()   { mDebugOnScreen = mDebugRTT = {}; }

    //--------------------------------------------------------------------------
    // Scene capture queue
    //--------------------------------------------------------------------------

    std::vector<SceneCaptureRequest> mSceneCaptureQueue {};

    // DrawToRenderTarget() 実行中(true)かどうか。
    // BuildFrameQueues() 側で、SceneCapture 用の一時カメラ切り替え中は
    // シャドウのライトVPを再計算しない、といった分岐に使う。
    bool mIsDrawingCapture { false };

    //--------------------------------------------------------------------------
    // Lighting / Shadow
    //--------------------------------------------------------------------------

    std::shared_ptr<class LightingManager> mLightingManager;

    float mShadowNear        { 10.0f };
    float mShadowFar         { 100.0f };
    float mShadowOrthoWidth  { 100.0f };
    float mShadowOrthoHeight { 100.0f };
    float mShadowBias        { 0.0015f };

    int   mShadowFBOWidth    { 4096 };
    int   mShadowFBOHeight   { 4096 };

    static constexpr int kShadowCascadeCount = kShadowCascadeCountMax;

    // mShadowFBO / mShadowMapTexture / mLightSpaceMatrix は GL 固有リソース → GLRenderer.h の private へ移動済み

    float mCascadeSplit0 { 25.0f };
    float mCascadeBlend  { 6.0f };
    
    bool mEnableShadow { true };

    //--------------------------------------------------------------------------
    // Validation (VK限定。GLは無視してよい)
    //  - Renderer_Settings.jsonの"validation"で設定可能（Debugビルドのみ有効。
    //    Releaseビルドでは常に無効）
    //--------------------------------------------------------------------------
    bool mEnableValidation { true };
    bool mEnableGpuAssistedValidation { false };

    //--------------------------------------------------------------------------
    // Post effect
    //--------------------------------------------------------------------------

    // メインシーン（ポスト用）RenderTarget
    std::shared_ptr<IRenderTarget> mSceneRT;

    // 2段ポストエフェクト用の中間RenderTarget（stage0の出力 / stage1の入力）
    std::shared_ptr<IRenderTarget> mPostMidRT;

    // ポスト設定
    PostEffectDesc mPost {};

    //--------------------------------------------------------------------------
    // Fade
    //--------------------------------------------------------------------------

    float   mFadeAlpha  { 0.0f }; // 0=表示, 1=完全暗転
    Vector3 mFadeColor  { 0, 0, 0 };
    bool    mEnableFade { false };

    //--------------------------------------------------------------------------
    // Geometry
    //--------------------------------------------------------------------------

    std::shared_ptr<class VertexArray> mFullScreenQuad;
    std::shared_ptr<class VertexArray> mSpriteQuad;
    std::shared_ptr<class VertexArray> mSurfaceQuad;

    // Called once per frame, after the backend can safely reuse its slot.
    void BeginPolylineFrame(std::size_t frameIndex);
    void ClearPolylineBuffers();

    struct PolylineBuffer
    {
        std::unique_ptr<class VertexArray> geometry;
        unsigned int pointCapacity = 0;
    };
    std::vector<std::vector<PolylineBuffer>> mPolylineFrames;
    std::size_t mPolylineFrameIndex = 0;
    std::size_t mPolylineBufferCursor = 0;
    std::vector<float> mPolylineVertices;
    std::vector<unsigned int> mPolylineIndices;

    void CreateFullScreenQuad();
    void CreateSpriteVerts();
    void CreateSurfaceQuad();

    //--------------------------------------------------------------------------
    // Shaders
    //--------------------------------------------------------------------------

    std::string mShaderPath { "ToyLib/Shaders/" };


    //--------------------------------------------------------------------------
    // Visual components
    //--------------------------------------------------------------------------

    std::vector<class VisualComponent*> mVisualComps;

    //--------------------------------------------------------------------------
    // Internal init
    //--------------------------------------------------------------------------

    bool LoadSettings(const std::string& defaultPath, const std::string& userPath);
    virtual bool InitializeShadowMapping() { return false; }

    //--------------------------------------------------------------------------
    // OpenGL dispatch helpers (DrawPass layer)
    //--------------------------------------------------------------------------

    void DrawBucket_World(const std::vector<uint32_t>& bucket);
    void DrawBucket_Shadow(const std::vector<uint32_t>& bucket, int cascadeIndex);

    // SortBucket_Shadow でシェーダー/パイプラインをまとめるためのキー
    //  GL  : ptrGLShader のアドレス（SetActive 削減）
    //  VK  : ptrVKPipeline のアドレス（bind 削減）
    virtual uint64_t GetPipelineSortKey(const PipelineHandle& h) const { return 0; }

    virtual void ApplyState(const RenderItem& it) {};
    virtual void DrawItem(const RenderItem& it, RenderPass pass, int cascadeIndex) {};

    //--------------------------------------------------------------------------
    // DrawPass
    //--------------------------------------------------------------------------

    RenderQueue     mRenderQueue;
    FrameBuckets    mBuckets;

    void BuildFrameQueues();
    void SortBucket(std::vector<uint32_t>& bucket);
    void SortBucket_Shadow(std::vector<uint32_t>& bucket);

    
    virtual bool BeginFrame() = 0;

    // カスケードのライトVP行列を「今のフレームのカメラ/ライト」から再計算する。
    // BuildFrameQueues() がシャドウキャスターのカリング判定に使うため、
    // DrawShadowPass() より前（BuildFrameQueues 冒頭）で呼ばれる。
    virtual void UpdateShadowLightMatrices() {}

    virtual void DrawShadowPass() = 0;
    virtual void RestoreAfterShadowPass() = 0;

    virtual void DrawSkyPass() = 0;
    virtual void DrawWorldPass() = 0;
    virtual void DrawOverlayScreenPass() = 0;
    virtual void DrawFadePass() = 0;
    virtual void DrawPostEffectPass() = 0;
    virtual void DrawUIPass() = 0;

    virtual void EndFrame() = 0;

    //--------------------------------------------------------------------------
    // Camera stack
    //--------------------------------------------------------------------------

    struct CameraState
    {
        Matrix4 view;
        Matrix4 proj;
        Matrix4 viewProj;
        Matrix4 invView;
    };

    std::vector<CameraState> mCameraStack;

    void PushCameraState();
    void PopCameraState();
    void SetCameraState(const CameraState& s);
    
};

} // namespace toy
