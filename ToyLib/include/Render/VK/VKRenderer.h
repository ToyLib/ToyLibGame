//======================================================================
// VKRenderer
//  Vulkan のフレーム進行と描画リソースを管理する。
//  ・set 0 はワールドと UI で分け、描画パスに合わせて切り替える。
//  ・set 1 はベースマップ用。必要に応じて専用のプールを増設する。
//  ・set 2 は描画ごとにボーン行列を確保し、別の個体による上書きを防ぐ。
//  ・set 3 はライト視点で生成したシャドウマップの参照に使う。
//======================================================================
#pragma once

#include "Render/IRenderer.h"
#include "Render/VK/Pipeline/VKPipelineLibrary.h"
#include "Render/VK/VKBaseMapDescriptorCache.h"
#include "Render/VK/VKUniformSet.h"
#include "Utils/MathUtil.h"

#include <SDL3/SDL.h>
#include <vulkan/vulkan.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace toy
{

class Application;
class Texture;
class VKParticleBackend;
class VKComputePipeline;
struct VKResolvedPipeline;

struct ParticleComputeJob
{
    VKParticleBackend* backend { nullptr };
    float deltaTime            { 0.0f };
};

//======================================================================
// VKRenderer
//======================================================================
class VKRenderer : public IRenderer
{
public:
    //==========================================================
    // ライフサイクル（IRenderer）
    //==========================================================
    VKRenderer();
    virtual ~VKRenderer();

    bool Initialize(const Application* app) override;
    void Shutdown() override;

    // 追加描画用の借用ハンドル。デバイスと画面用パスは Renderer が所有する。
    struct OverlayDevice
    {
        VkInstance instance;
        VkPhysicalDevice physicalDevice;
        VkDevice device;
        uint32_t queueFamily;
        VkQueue queue;
        uint32_t imageCount;
        uint32_t framesInFlight;
        VkRenderPass renderPass;
        uint64_t generation;
    };
    struct OverlayFrame
    {
        VkCommandBuffer commands;
        VkRenderPass renderPass;
        uint64_t generation;
    };
    OverlayDevice GetOverlayDevice() const;
    // Submit 中だけ有効。画面に描画できない場合は commands が VK_NULL_HANDLE。
    OverlayFrame GetOverlayFrame() const;

    void WaitIdle() override;

    std::shared_ptr<IRenderTarget> CreateRenderTarget() override;

    void OnWindowResized(int pixelW, int pixelH) override;

    void SetVSync(bool enable) override;

    // Texture アンロード時にキャッシュから該当エントリを除去
    void OnTextureUnloaded(const class Texture* tex);

    bool BeginFrame() override;
    void EndFrame() override;
    void KeepGeometryForFrame(const std::shared_ptr<VertexArray>& geometry) override
    {
        if (!mFrames.empty()) mFrames[mFrameIndex].geometry.push_back(geometry);
    }

    //==========================================================
    // 描画フェーズ（IRenderer）
    //  - swapchain renderpass は World/UI を同一pass内で描く前提
    //==========================================================
    Matrix4 GetLightSpaceMatrix(int cascadeIndex) const override;

    void DrawShadowPass() override;
    void RestoreAfterShadowPass() override;
    void DrawBackgroundPass() override;
    void DrawSkyPass() override;
    void DrawWorldPass() override;
    void DrawOverlayScreenPass() override;
    void DrawFadePass() override;
    void DrawPostEffectPass() override;
    void DrawUIPass() override;

    // “描画1単位”
    void DrawItem(const RenderItem& it, RenderPass pass, int cascadeIndex) override;

private:
    // DrawItem タイプ別分割（private helpers）
    void DrawItem_Shadow(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet, VKResolvedPipeline pipeline);
    void DrawItem_Sprite(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet, VKResolvedPipeline pipeline);
    void DrawItem_Mesh(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet, VKResolvedPipeline pipeline);
    void DrawItem_Skinned(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                          VKResolvedPipeline pipeline);
    void DrawItem_UnlitQuad(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                            VKResolvedPipeline pipeline);
    void DrawItem_SkyDome(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                          VKResolvedPipeline pipeline);
    void DrawItem_Overlay(VkCommandBuffer cmd, const RenderItem& it, VKResolvedPipeline pipeline);
    void DrawItem_Debug(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet, VKResolvedPipeline pipeline);
    void DrawItem_Surface(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                          VKResolvedPipeline pipeline);
    void DrawItem_Particle(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                           VKResolvedPipeline pipeline);

public:
    // bucket draw（VKRenderer専用補助）
    void DrawBucket_UI(const std::vector<uint32_t>& bucket);
    void DrawBucket_Sky(const std::vector<uint32_t>& bucket);
    void DrawBucket_OverlayScreen(const std::vector<uint32_t>& bucket);

    PipelineHandle GetPipelineHandle(const std::string& name) override;
    uint64_t GetPipelineSortKey(const PipelineHandle& h) const override;

    const VkDevice GetVKDevice() const
    {
        return mDevice;
    }
    const VkPhysicalDevice GetVKPhysicalDevice() const
    {
        return mPhysicalDevice;
    }

public:
    //==========================================================
    // Descriptor / UBO（set=0/1/2/3 の管理）
    //==========================================================
    bool CreateDescriptorPool();
    void DestroyDescriptorPool();

    // SceneUBO + SceneSet(set=0) は World/UI 両方作る
    bool CreateSceneUBO();
    void DestroySceneUBO();

    // ワールド用と UI 用の定数を互いに上書きしないよう、更新先を明示する。
    void UpdateSceneUBO_World();                       // mSceneUniformWorld
    void UpdateSceneUBO_UI(const Matrix4& uiViewProj); // mSceneUniformUI

    // fallback texture（set=1）のセットアップ
    bool CreateSceneDescriptorSet();

    // BaseMap(set=1)
    VkDescriptorSet GetOrCreateBaseMapSet(const Texture* tex, const char* pipelineName);

    VkDescriptorPool GetDescriptorPool() const
    {
        return mDescPool;
    }
    VkCommandBuffer GetCurrentCommandBuffer() const
    {
        if (mFrames.empty())
        {
            return VK_NULL_HANDLE;
        }
        return mFrames[mFrameIndex].cmd;
    }

private:
    //==========================================================
    // Vulkan 初期化（大枠）
    //==========================================================
    bool CreateInstance();
    bool CreateSurface();
    bool PickPhysicalDevice();
    bool CreateDeviceAndQueues();
    bool CreateSwapchainAndViews();

    // swapchain depth
    bool CreateDepthForSwapchain();
    void DestroyDepthForSwapchain();

    // swapchain pass
    bool CreateRenderPass();
    bool CreateFramebuffers();

    // cmd / sync
    bool CreateCommandPoolAndBuffers();
    bool CreateSyncObjects();

    // swapchain recreate
    bool RecreateSwapchain();
    void CleanupSwapchain();

    // pipelines
    bool BuildDefaultPipelines();

private:
    //==========================================================
    // コマンド（one-time cmd）
    //==========================================================
    VkCommandBuffer BeginOneTimeCommands();
    void EndOneTimeCommands(VkCommandBuffer cmd);

private:
    //==========================================================
    // バッファ（host-visible）
    //==========================================================
    bool CreateBufferHostVisible(VkDeviceSize size, VkBufferUsageFlags usage, VkBuffer& outBuf, VkDeviceMemory& outMem);

    bool UploadToBuffer(VkDeviceMemory mem, const void* data, VkDeviceSize size);

private:
    //==========================================================
    // Swapchain renderpass 制御
    //  - World と UI を “同一 renderpass 内” で描くための補助
    //==========================================================
    void BeginSwapchainRenderPassIfNeeded();
    void EndSwapchainRenderPassIfNeeded();

private:
    //==========================================================
    // 主要ハンドル
    //==========================================================
    SDL_Window* mWindow { nullptr };

    VkInstance mInstance                     { VK_NULL_HANDLE };
    VkSurfaceKHR mSurface                    { VK_NULL_HANDLE };
    VkDebugUtilsMessengerEXT mDebugMessenger { VK_NULL_HANDLE };
    // mEnableValidation / mEnableGpuAssistedValidation は IRenderer 側
    // (Renderer_Settings.jsonの"validation"で設定可能)

    VkPhysicalDevice mPhysicalDevice { VK_NULL_HANDLE };
    VkDevice mDevice                 { VK_NULL_HANDLE };

    VkQueue mQueueGraphics        { VK_NULL_HANDLE };
    VkQueue mQueuePresent         { VK_NULL_HANDLE };
    uint32_t mQueueFamilyGraphics { UINT32_MAX };
    uint32_t mQueueFamilyPresent  { UINT32_MAX };

private:
    //==========================================================
    // Swapchain / Views
    //==========================================================
    VkSwapchainKHR mSwapchain { VK_NULL_HANDLE };
    VkSurfaceFormatKHR mSwapchainFormat{};
    VkExtent2D mSwapchainExtent{};

    std::vector<VkImage> mSwapchainImages;
    std::vector<VkImageView> mSwapchainImageViews;

private:
    //==========================================================
    // Depth（swapchain 用）
    //==========================================================
    VkFormat mDepthFormat       { VK_FORMAT_UNDEFINED };
    VkImage mDepthImage         { VK_NULL_HANDLE };
    VkDeviceMemory mDepthMemory { VK_NULL_HANDLE };
    VkImageView mDepthImageView { VK_NULL_HANDLE };

private:
    //==========================================================
    // RenderPass / Framebuffers（swapchain）
    //==========================================================
    VkRenderPass mRenderPass { VK_NULL_HANDLE };
    std::vector<VkFramebuffer> mFramebuffers;

private:
    //==========================================================
    // Command buffers / Synchronization（FrameSync）
    //==========================================================
    VkCommandPool mCommandPool { VK_NULL_HANDLE };

    struct FrameSync
    {
        VkCommandBuffer cmd        { VK_NULL_HANDLE };
        VkSemaphore imageAvailable { VK_NULL_HANDLE };
        VkFence inFlight           { VK_NULL_HANDLE };
        std::vector<std::shared_ptr<VertexArray>> geometry;
    };

    std::vector<FrameSync> mFrames;
    uint32_t mFrameIndex        { 0 };
    uint32_t mImageIndex        { 0 };
    bool mNeedRecreateSwapchain { false };
    uint64_t mRenderPassGeneration { 0 };

    // vkQueueSubmit/vkWaitForFences等が致命的に失敗した場合に立てる。
    //   一度立ったら以降のBeginFrame()は即falseを返し、
    //   signalされないfenceをUINT64_MAXで待ち続けて無限フリーズするのを防ぐ。
    bool mDeviceLost         { false };

    float mWindowDisplayScale { 1.0f };

    // swapchain renderpass の中に居るか（World/UI を同一passで描くため）
    bool mIsInRenderPass { false };

private:
    //==========================================================
    // Pipeline
    //==========================================================
    VKPipelineLibrary mPipelines;

private:
    //==========================================================
    // DescriptorPool / SceneUBO / SceneSet（set=0）
    //  - mDescPool は UBO 系（Scene set=0 / Skinned set=2 / Sky / Overlay）用
    //==========================================================
    VkDescriptorPool mDescPool { VK_NULL_HANDLE };

    // SceneUBO + SceneSet（per frame, set=0）: World / UI
    VKUniformSet mSceneUniformWorld;
    VKUniformSet mSceneUniformUI;

    std::vector<VkFence> mImagesInFlight;

    // renderFinishedはpresent(スワップチェーンimage単位)が待つセマフォなので、
    //   frame-in-flight単位ではなくswapchain image単位で持つ必要がある。
    //   frame単位のまま使うと、frame数とimage数が一致しない/acquire順が
    //   ラウンドロビンにならないケースで「まだ使用中のセマフォを再signal」する
    //   VUID-vkQueueSubmit-pSignalSemaphores-00067違反になり得る
    //   （Validation Layerで実際に検出：AMD device lostの原因候補）。
    std::vector<VkSemaphore> mRenderFinishedByImage;

private:
    //==========================================================
    // BaseMap(set=1) + fallback(1x1 white)
    //  - テクスチャ→DescriptorSetのキャッシュ/プール管理はVKBaseMapDescriptorCacheに委譲
    //==========================================================
    VKBaseMapDescriptorCache mBaseMapCache;

private:
    //==========================================================
    // Skinned palette slot pool（set=2）
    //  - draw ごとに UBO/DS を切る（同一cmd内の上書き事故を避ける）
    //==========================================================
    struct SkinnedPaletteSlot
    {
        VkBuffer ubo        { VK_NULL_HANDLE };
        VkDeviceMemory mem  { VK_NULL_HANDLE };
        VkDescriptorSet set { VK_NULL_HANDLE }; // set=2（mDescPool）
        uint32_t capacity   { 0 };                // 確保済みのボーン数（このバッファが保持できる上限）
    };

    // シェーダ側 (VK/src/SkinnedMesh.vert, Shadow_SkinnedMesh.vert) は
    // runtime-sized array（SSBO, mat4 matrixPalette[];）なのでコンパイル時の上限は無い。
    // バッファは AcquireSkinnedSet() 内で必要なボーン数ぶんだけ確保/成長させる。
    // これは設計上の上限ではなく、壊れたデータによる暴走確保を防ぐための安全弁。
    static constexpr uint32_t kPaletteSanityCap { 8192 };

    std::vector<std::vector<SkinnedPaletteSlot>> mSkinnedSlots;
    std::vector<uint32_t> mSkinnedSlotCursor;

    VkDescriptorSet AcquireSkinnedSet(const Matrix4* palette, uint32_t paletteCount, const char* pipelineName);

    void DestroySkinnedSlots();

private:
    //==========================================================
    // Texture(VKTextureGPU)の遅延破棄キュー
    //  - テキストテクスチャ等はTexture差し替えのたびに旧GPUオブジェクトが
    //    即destroyされていたが、in-flightな別フレームのコマンドバッファが
    //    まだ参照している可能性があり、AMD実機のdevice lostの原因候補と
    //    なっていた（Validation Layerで実際に検出）。
    //    BeginFrame()を経由してmFrames.size()回分待ってから実際に破棄する
    //    ことで、GPU使用完了を保証する。
    //==========================================================
    struct RetiredGpuTexture
    {
        VkSampler sampler        { VK_NULL_HANDLE };
        VkImageView view         { VK_NULL_HANDLE };
        VkImage image            { VK_NULL_HANDLE };
        VkDeviceMemory mem       { VK_NULL_HANDLE };
        uint32_t framesRemaining { 0 };
    };

    std::vector<RetiredGpuTexture> mRetiredTextures;

    void RetireTextureHandles(VkSampler sampler, VkImageView view, VkImage image, VkDeviceMemory mem);
    void FlushRetiredTextures(bool force);

public:
    //==========================================================
    // Particle compute pipeline/buffer(VKParticleBackend)の遅延破棄キュー
    //  - Actor破棄やReset()でエフェクトが再構築されるたびにcompute update用
    //    pipeline/ping-pong bufferが即destroyされていたが、in-flightな
    //    別フレームのコマンドバッファがまだ参照している可能性があり、
    //    device lostの原因となっていた（Validation Layerで実際に検出）。
    //    テクスチャと同様、BeginFrame()を経由してmFrames.size()回分
    //    待ってから実際に破棄することで、GPU使用完了を保証する。
    //==========================================================
    void RetireParticleGpuResources(std::unique_ptr<VKComputePipeline> pipeline,
                                     VkBuffer bufferA, VkDeviceMemory memoryA,
                                     VkBuffer bufferB, VkDeviceMemory memoryB);

private:
    struct RetiredParticleGpu
    {
        std::unique_ptr<VKComputePipeline> pipeline;
        VkBuffer bufferA         { VK_NULL_HANDLE };
        VkDeviceMemory memoryA   { VK_NULL_HANDLE };
        VkBuffer bufferB         { VK_NULL_HANDLE };
        VkDeviceMemory memoryB   { VK_NULL_HANDLE };
        uint32_t framesRemaining { 0 };
    };

    std::vector<RetiredParticleGpu> mRetiredParticleGpu;

    void FlushRetiredParticleGpu(bool force);

private:
    //==========================================================
    // Shadow mapping（Vulkan）
    //==========================================================
    bool CreateShadowResources();
    void DestroyShadowResources();

    bool CreateShadowSceneUBOAndSet();
    void DestroyShadowSceneUBOAndSet();

    void UpdateShadowLightMatrices() override;
    void UpdateShadowSceneUBO(int cascadeIndex);

    bool BuildShadowPipelinesOnly();

    int mShadowCascadeIndex { -1 };

    struct ShadowCascade
    {
        VkImage depthImg        { VK_NULL_HANDLE };
        VkDeviceMemory depthMem { VK_NULL_HANDLE };
        VkImageView depthView   { VK_NULL_HANDLE };
        VkFramebuffer fb        { VK_NULL_HANDLE };

        Matrix4 lightVP { Matrix4::Identity };
    };

    static constexpr int kShadowCascadeCount { 2 };

    VkExtent2D mShadowExtent    { 0, 0 };
    VkFormat mShadowDepthFormat { VK_FORMAT_UNDEFINED };

    std::vector<ShadowCascade> mShadowCascades;

    VkRenderPass mShadowRenderPass { VK_NULL_HANDLE };
    VkSampler mShadowSampler       { VK_NULL_HANDLE };

    std::array<VKUniformSet, kShadowCascadeCount> mShadowUniform;

private:
    //==========================================================
    // Shadow: sampled descriptor（set=3）
    //==========================================================
    VkDescriptorSetLayout mShadowMapSetLayout { VK_NULL_HANDLE };
    std::vector<VkDescriptorSet> mShadowMapSet;

    std::array<bool, 2> mShadowIsSampledLayout { false, false };

    bool CreateShadowMapSetLayoutAndSets();
    void DestroyShadowMapSetLayoutAndSets();

    bool CreateShadowSampleSet();
    void UpdateShadowSampleSet();

    VkDescriptorSet GetShadowMapSetForCurrentFrame() const
    {
        if (mFrameIndex >= mShadowMapSet.size())
        {
            return VK_NULL_HANDLE;
        }
        return mShadowMapSet[mFrameIndex];
    }

    VkDescriptorPool mShadowDescPoolUsed { VK_NULL_HANDLE };

    void TransitionShadowDepthToSampledIfNeeded(VkCommandBuffer cmd);

private:
    //==========================================================
    // SkyDome (set=1 UBO)
    //==========================================================
    bool CreateSkyUBO();
    void DestroySkyUBO();
    void UpdateSkyUBO(const SkyDomePayload& sky);

    VKUniformSet mSkyUniform;

private:
    //==========================================================
    // OverlayScreen / WeatherOverlay (set=1 UBO)
    //==========================================================
    bool CreateOverlayUBO();
    void DestroyOverlayUBO();
    void UpdateOverlayUBO(const OverlayPayload& overlay);

    VKUniformSet mOverlayUniform;

private:
    //==========================================================
    // 空 DescriptorSet（setの穴埋め用）
    //==========================================================
    struct EmptySetKey
    {
        // frame は含めない — 空セットはバインディングなしで全フレーム共用可能
        std::string pipelineName;
        uint32_t setIndex { 0 };

        bool operator==(const EmptySetKey& o) const
        {
            return setIndex == o.setIndex && pipelineName == o.pipelineName;
        }
    };

    struct EmptySetKeyHash
    {
        size_t operator()(const EmptySetKey& k) const noexcept
        {
            size_t h = 1469598103934665603ull;
            auto mix = [&](size_t v)
            {
                h ^= v;
                h *= 1099511628211ull;
            };

            mix(std::hash<std::string>{}(k.pipelineName));
            mix(std::hash<uint32_t>{}(k.setIndex));
            return h;
        }
    };

    std::unordered_map<EmptySetKey, VkDescriptorSet, EmptySetKeyHash> mEmptySetCache;

    VkDescriptorSet GetOrCreateEmptySet(const char* pipelineName, uint32_t setIndex);
    void ClearEmptySetCache();

private:
    //==========================================================
    // SceneCapture
    //  - mIsDrawingCapture は IRenderer 側で共有定義（BuildFrameQueue が参照するため）
    //==========================================================
    static constexpr uint32_t kMaxSceneCaptureSlots { 8 };

    std::array<VKUniformSet, kMaxSceneCaptureSlots> mCaptureUniform;

    uint32_t mCaptureSlotCursor { 0 };
    int mActiveCaptureSlot      { -1 };

    // SceneCapture
    bool CreateSceneUBO_Capture();
    void DestroySceneUBO_Capture();
    void UpdateSceneUBO_Capture(const Matrix4& viewProj);
    void DrawToRenderTarget(const SceneCaptureRequest& req) override;

private:
private:
    //==========================================================
    // PostEffect
    //  - descriptor は per-frame × per-stage 固定
    //    (2段チェーンをレコード中に同じセットを書き換えると、
    //     GPU実行時に両ステージが最後の書き込み内容を見てしまうため、
    //     ステージごとに別のdescriptor setを使う)
    //==========================================================
    static constexpr uint32_t kPostStageSlots { 2 };

    std::vector<VkDescriptorSet> mPostEffectSets; // size = frameCount * kPostStageSlots
    VkDescriptorSetLayout mPostEffectSetLayout { VK_NULL_HANDLE };

    bool CreatePostEffectDescriptorSets();
    void UpdatePostEffectDescriptorSet(uint32_t setIndex, const Texture* inputTex);

    // 2段目用の中間オフスクリーンターゲット(mPostMidRTを使う) + 専用パイプライン(color-only render pass)
    bool mPostMidPipelineReady { false };
    bool EnsurePostMidPipeline();
    bool EnsurePostMidTarget();

    bool mRenderToSceneRTThisFrame { false };

public:
    void EnqueueParticleCompute(VKParticleBackend* backend, float deltaTime);
    void DequeueParticleCompute(VKParticleBackend* backend);
    void RecordQueuedParticleComputes(VkCommandBuffer cmd);

private:
    std::vector<ParticleComputeJob> mParticleComputeJobs{};
};

} // namespace toy
