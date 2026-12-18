//======================================================================
// Render/VK/VKRenderer_Pipelines.cpp
//  通常描画と影生成のパイプラインを構築する。
//  影用のレンダーパスに合わせ、影生成に必要なパイプラインだけを再構築できる。
//======================================================================
#include "Render/VK/VKRenderer.h"

#include "Engine/Core/Application.h"
#include "Render/RenderBackendState.h"
#include "Render/VK/Pipeline/VKPipelinePresets.h"
#include "Render/VK/VKSceneRenderTarget.h"
#include "Render/VK/VKUtil.h"

#include <SDL3/SDL_vulkan.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <iostream>
#include <set>
#include <vector>

namespace toy
{

//--------------------------------------------------------------
// ctor/dtor
//--------------------------------------------------------------
/*
bool VKRenderer::BuildDefaultPipelines()
{
    const std::string base = mShaderPath + "VK/spv/";

    //==========================================================
    // swapchain recreate 等で呼ばれるので、古い pipeline を確実に破棄
    //==========================================================
    mPipelines.DestroyAll();

    // pipeline を作り直したら setLayout が変わる可能性がある
    mBaseMapCache.Clear();



    //==========================================================
    // 1) Swapchain(RenderPass/Extent) 用パイプライン
    //==========================================================
    // Sprite
    {
        VKPipelineDesc sprite = toy::VKPipelinePresets::MakeSprite(base);
        if (!mPipelines.CreatePipeline("Sprite", mDevice, mRenderPass, mSwapchainExtent, sprite))
        {
            return false;
        }
    }

    // UnlitQuad
    {
        VKPipelineDesc uq = toy::VKPipelinePresets::MakeUnlitQuad(base);
        if (!mPipelines.CreatePipeline("UnlitQuad", mDevice, mRenderPass, mSwapchainExtent, uq))
        {
            return false;
        }
    }

    // UnlitWire
    {
        VKPipelineDesc wire = toy::VKPipelinePresets::MakeUnlitWire(base);
        if (!mPipelines.CreatePipeline("UnlitWire", mDevice, mRenderPass, mSwapchainExtent, wire))
        {
            return false;
        }
        wire.depthWrite = false;
        if (!mPipelines.CreatePipeline("UnlitWire_NoDepthWrite", mDevice, mRenderPass, mSwapchainExtent, wire))
        {
            return false;
        }
    }

    // Mesh + Mesh_CW
    {
        VKPipelineDesc mesh = toy::VKPipelinePresets::MakeMesh(base);

        mesh.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        mesh.cullMode  = VK_CULL_MODE_BACK_BIT;

        if (!mPipelines.CreatePipeline("Mesh", mDevice, mRenderPass, mSwapchainExtent, mesh))
        {
            return false;
        }

        VKPipelineDesc meshNoCull = mesh;
        meshNoCull.cullMode = VK_CULL_MODE_NONE;
        if (!mPipelines.CreatePipeline("Mesh_NoCull", mDevice, mRenderPass, mSwapchainExtent, meshNoCull))
        {
            return false;
        }

        VKPipelineDesc meshCW = mesh;
        meshCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

        if (!mPipelines.CreatePipeline("Mesh_CW", mDevice, mRenderPass, mSwapchainExtent, meshCW))
        {
            return false;
        }
    }

    // RenderSurface
    {
        VKPipelineDesc surf = toy::VKPipelinePresets::MakeRenderSurface(base);

        surf.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        surf.cullMode  = VK_CULL_MODE_BACK_BIT;

        if (!mPipelines.CreatePipeline("RenderSurface", mDevice, mRenderPass, mSwapchainExtent, surf))
        {
            return false;
        }

        // 必要になったら CW 版も追加可能
        // VKPipelineDesc surfCW = surf;
        // surfCW.frontFace = VK_FRONT_FACE_CLOCKWISE;
        // if (!mPipelines.CreatePipeline("RenderSurface_CW", mDevice, mRenderPass, mSwapchainExtent, surfCW))
        // {
        //     return false;
        // }
    }

    // SkyDome
    {
        VKPipelineDesc sky = toy::VKPipelinePresets::MakeSkyDome(base);
        if (!mPipelines.CreatePipeline("SkyDome", mDevice, mRenderPass, mSwapchainExtent, sky))
        {
            return false;
        }
    }

    // WeatherOverlay
    {
        VKPipelineDesc ov = toy::VKPipelinePresets::MakeWeatherOverlay(base);
        if (!mPipelines.CreatePipeline("WeatherOverlay", mDevice, mRenderPass, mSwapchainExtent, ov))
        {
            return false;
        }
    }

    // WeatherOverlayAdd
    {
        VKPipelineDesc ovAdd = toy::VKPipelinePresets::MakeWeatherOverlayAdd(base);
        if (!mPipelines.CreatePipeline("WeatherOverlayAdd", mDevice, mRenderPass, mSwapchainExtent, ovAdd))
        {
            return false;
        }
    }

    // Fade
    {
        VKPipelineDesc fade = toy::VKPipelinePresets::MakeFade(base);
        if (!mPipelines.CreatePipeline("Fade", mDevice, mRenderPass, mSwapchainExtent, fade))
        {
            return false;
        }
    }


    // PostEffect
    {
        mPostEffectSets.clear();
        mPostEffectSetLayout = VK_NULL_HANDLE;

        VKPipelineDesc post = toy::VKPipelinePresets::MakePostEffect(base);
        if (!mPipelines.CreatePipeline("PostEffect", mDevice, mRenderPass, mSwapchainExtent, post))
        {
            return false;
        }

        VKPipeline* pipe = mPipelines.Get("PostEffect");
        if (!pipe || !pipe->IsValid())
        {
            return false;
        }

        mPostEffectSetLayout = pipe->GetSetLayout(0);
        if (mPostEffectSetLayout == VK_NULL_HANDLE)
        {
            std::cerr << "[VKRenderer] PostEffect set0 layout null\n";
            return false;
        }
    }

    // SkinnedMesh + SkinnedMesh_CW
    {
        VKPipelineDesc sk = toy::VKPipelinePresets::MakeSkinnedMesh(base);

        sk.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        sk.cullMode  = VK_CULL_MODE_BACK_BIT;

        if (!mPipelines.CreatePipeline("SkinnedMesh", mDevice, mRenderPass, mSwapchainExtent, sk))
        {
            return false;
        }

        VKPipelineDesc skCW = sk;
        skCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

        if (!mPipelines.CreatePipeline("SkinnedMesh_CW", mDevice, mRenderPass, mSwapchainExtent, skCW))
        {
            return false;
        }
    }

    // Particle
    {
        VKPipelineDesc particle = toy::VKPipelinePresets::MakeParticle(base);
        if (!mPipelines.CreatePipeline("Particle", mDevice, mRenderPass, mSwapchainExtent, particle))
        {
            return false;
        }
    }

    //==========================================================
    // 2) Shadow(RenderPass/Extent) 用パイプライン
    //==========================================================
    if (mShadowRenderPass != VK_NULL_HANDLE &&
        mShadowExtent.width > 0 && mShadowExtent.height > 0)
    {
        // Shadow_Mesh
        {
            VKPipelineDesc sd = toy::VKPipelinePresets::MakeShadowMesh(base);

            sd.cullMode  = VK_CULL_MODE_BACK_BIT;
            sd.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowMesh", mDevice, mShadowRenderPass, mShadowExtent, sd))
            {
                return false;
            }

            VKPipelineDesc sdCW = sd;
            sdCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowMesh_CW", mDevice, mShadowRenderPass, mShadowExtent, sdCW))
            {
                return false;
            }
        }

        // ShadowSkinned
        {
            VKPipelineDesc sd = toy::VKPipelinePresets::MakeShadowSkinnedMesh(base);

            sd.cullMode  = VK_CULL_MODE_BACK_BIT;
            sd.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowSkinned", mDevice, mShadowRenderPass, mShadowExtent, sd))
            {
                return false;
            }

            VKPipelineDesc sdCW = sd;
            sdCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowSkinned_CW", mDevice, mShadowRenderPass, mShadowExtent, sdCW))
            {
                return false;
            }
        }
    }

    return true;
}
*/
bool VKRenderer::BuildDefaultPipelines()
{
    const std::string base = mShaderPath + "VK/spv/";

    //==========================================================
    // swapchain recreate 等で呼ばれるので、古い pipeline を確実に破棄
    //==========================================================
    mPipelines.DestroyAll();

    // pipeline を作り直したら setLayout が変わる可能性がある
    mBaseMapCache.Clear();

    // Skinned palette(set=2)の VkDescriptorSet も古い setLayout に紐づいたまま残ってしまうため、
    // ここで破棄する（破棄しないと次回 AcquireSkinnedSet() が解放済み layout の
    // DescriptorSet を vkUpdateDescriptorSets してクラッシュする）
    DestroySkinnedSlots();

    // PostEffect は pipeline recreate 後に layout を取り直す
    mPostEffectSets.clear();
    mPostEffectSetLayout = VK_NULL_HANDLE;

    // "PostEffectMid"(2段目用パイプライン)も mPipelines.DestroyAll() で消えるため、
    // 次回 DrawPostEffectPass() で作り直させる
    mPostMidPipelineReady = false;

    //==========================================================
    // 1) Swapchain(RenderPass/Extent) 用パイプライン
    //==========================================================
    // Sprite
    {
        VKPipelineDesc sprite = toy::VKPipelinePresets::MakeSprite(base);
        if (!mPipelines.CreatePipeline("Sprite", mDevice, mRenderPass, mSwapchainExtent, sprite))
        {
            std::cerr << "[VKRenderer] Failed pipeline: Sprite\n";
            return false;
        }
        sprite.blendMode = VKPipelineDesc::BlendMode::Additive;
        if (!mPipelines.CreatePipeline("Sprite_Add", mDevice, mRenderPass, mSwapchainExtent, sprite))
        {
            std::cerr << "[VKRenderer] Failed pipeline: Sprite_Add\n";
            return false;
        }
    }

    // UnlitQuad
    {
        VKPipelineDesc uq = toy::VKPipelinePresets::MakeUnlitQuad(base);
        if (!mPipelines.CreatePipeline("UnlitQuad", mDevice, mRenderPass, mSwapchainExtent, uq))
        {
            std::cerr << "[VKRenderer] Failed pipeline: UnlitQuad\n";
            return false;
        }
        auto masked = uq;
        masked.depthWrite = true;
        masked.blendMode = VKPipelineDesc::BlendMode::Opaque;
        if (!mPipelines.CreatePipeline("UnlitQuad_Mask", mDevice, mRenderPass, mSwapchainExtent, masked))
        {
            std::cerr << "[VKRenderer] Failed pipeline: UnlitQuad_Mask\n";
            return false;
        }
        // 同じ UnlitQuad シェーダーを使い、深度書き込みと背面カリングの組み合わせを用意する。
        // 両方が無効な場合は、上で作成した UnlitQuad を使う。
        struct UnlitMeshState
        {
            const char* name;
            bool depthWrite;
            VkCullModeFlags cullMode;
        };
        const UnlitMeshState meshStates[] = {
            {"UnlitMesh_DepthWrite", true, VK_CULL_MODE_NONE},
            {"UnlitMesh_CullBack", false, VK_CULL_MODE_BACK_BIT},
            {"UnlitMesh_CullBack_DepthWrite", true, VK_CULL_MODE_BACK_BIT},
        };
        for (const auto& state : meshStates)
        {
            auto mesh = uq;
            mesh.depthWrite = state.depthWrite;
            mesh.cullMode = state.cullMode;
            if (!mPipelines.CreatePipeline(state.name, mDevice, mRenderPass, mSwapchainExtent, mesh))
            {
                std::cerr << "[VKRenderer] Failed pipeline: " << state.name << '\n';
                return false;
            }
        }
        uq.blendMode = VKPipelineDesc::BlendMode::Additive;
        if (!mPipelines.CreatePipeline("UnlitQuad_Add", mDevice, mRenderPass, mSwapchainExtent, uq))
        {
            std::cerr << "[VKRenderer] Failed pipeline: UnlitQuad_Add\n";
            return false;
        }
    }

    // UnlitWire
    {
        VKPipelineDesc wire = toy::VKPipelinePresets::MakeUnlitWire(base);
        if (!mPipelines.CreatePipeline("UnlitWire", mDevice, mRenderPass, mSwapchainExtent, wire))
        {
            std::cerr << "[VKRenderer] Failed pipeline: UnlitWire\n";
            return false;
        }
        wire.depthWrite = false;
        if (!mPipelines.CreatePipeline("UnlitWire_NoDepthWrite", mDevice, mRenderPass, mSwapchainExtent, wire))
        {
            return false;
        }
    }

    // Mesh + Mesh_CW
    {
        VKPipelineDesc mesh = toy::VKPipelinePresets::MakeMesh(base);

        mesh.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        mesh.cullMode = VK_CULL_MODE_BACK_BIT;

        if (!mPipelines.CreatePipeline("Mesh", mDevice, mRenderPass, mSwapchainExtent, mesh))
        {
            std::cerr << "[VKRenderer] Failed pipeline: Mesh\n";
            return false;
        }

        VKPipelineDesc meshNoCull = mesh;
        meshNoCull.cullMode = VK_CULL_MODE_NONE;
        if (!mPipelines.CreatePipeline("Mesh_NoCull", mDevice, mRenderPass, mSwapchainExtent, meshNoCull))
        {
            return false;
        }

        VKPipelineDesc meshCW = mesh;
        meshCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

        if (!mPipelines.CreatePipeline("Mesh_CW", mDevice, mRenderPass, mSwapchainExtent, meshCW))
        {
            std::cerr << "[VKRenderer] Failed pipeline: Mesh_CW\n";
            return false;
        }

        auto ocean = VKPipelinePresets::MakeOcean(base);
        if (!mPipelines.CreatePipeline("Ocean", mDevice, mRenderPass, mSwapchainExtent, ocean))
        {
            std::cerr << "[VKRenderer] Failed pipeline: Ocean\n";
            return false;
        }
    }

    // RenderSurface
    {
        VKPipelineDesc surf = toy::VKPipelinePresets::MakeRenderSurface(base);

        surf.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        surf.cullMode = VK_CULL_MODE_BACK_BIT;

        if (!mPipelines.CreatePipeline("RenderSurface", mDevice, mRenderPass, mSwapchainExtent, surf))
        {
            std::cerr << "[VKRenderer] Failed pipeline: RenderSurface\n";
            return false;
        }

        // 必要になったら CW 版も追加可能
        // std::cerr << "[VKRenderer] Creating pipeline: RenderSurface_CW\n";
        // VKPipelineDesc surfCW = surf;
        // surfCW.frontFace = VK_FRONT_FACE_CLOCKWISE;
        // if (!mPipelines.CreatePipeline("RenderSurface_CW", mDevice, mRenderPass, mSwapchainExtent, surfCW))
        // {
        //     std::cerr << "[VKRenderer] Failed pipeline: RenderSurface_CW\n";
        //     return false;
        // }
    }

    // SkyDome
    {
        VKPipelineDesc sky = toy::VKPipelinePresets::MakeSkyDome(base);
        if (!mPipelines.CreatePipeline("SkyDome", mDevice, mRenderPass, mSwapchainExtent, sky))
        {
            std::cerr << "[VKRenderer] Failed pipeline: SkyDome\n";
            return false;
        }
    }

    // WeatherOverlay
    {
        VKPipelineDesc ov = toy::VKPipelinePresets::MakeWeatherOverlay(base);
        if (!mPipelines.CreatePipeline("WeatherOverlay", mDevice, mRenderPass, mSwapchainExtent, ov))
        {
            std::cerr << "[VKRenderer] Failed pipeline: WeatherOverlay\n";
            return false;
        }
    }

    // WeatherOverlayAdd
    {
        VKPipelineDesc ovAdd = toy::VKPipelinePresets::MakeWeatherOverlayAdd(base);
        if (!mPipelines.CreatePipeline("WeatherOverlayAdd", mDevice, mRenderPass, mSwapchainExtent, ovAdd))
        {
            std::cerr << "[VKRenderer] Failed pipeline: WeatherOverlayAdd\n";
            return false;
        }
    }

    // Fade
    {
        VKPipelineDesc fade = toy::VKPipelinePresets::MakeFade(base);
        if (!mPipelines.CreatePipeline("Fade", mDevice, mRenderPass, mSwapchainExtent, fade))
        {
            std::cerr << "[VKRenderer] Failed pipeline: Fade\n";
            return false;
        }
    }

    // PostEffect
    {

        VKPipelineDesc post = toy::VKPipelinePresets::MakePostEffect(base);
        if (!mPipelines.CreatePipeline("PostEffect", mDevice, mRenderPass, mSwapchainExtent, post))
        {
            std::cerr << "[VKRenderer] Failed pipeline: PostEffect\n";
            return false;
        }

        VKPipeline* pipe = mPipelines.Get("PostEffect");
        if (!pipe || !pipe->IsValid())
        {
            std::cerr << "[VKRenderer] Invalid pipeline after create: PostEffect\n";
            return false;
        }

        mPostEffectSetLayout = pipe->GetSetLayout(0);
        if (mPostEffectSetLayout == VK_NULL_HANDLE)
        {
            std::cerr << "[VKRenderer] PostEffect set0 layout null\n";
            return false;
        }
    }

    // SkinnedMesh + SkinnedMesh_CW
    {
        VKPipelineDesc sk = toy::VKPipelinePresets::MakeSkinnedMesh(base);

        sk.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        sk.cullMode = VK_CULL_MODE_BACK_BIT;

        if (!mPipelines.CreatePipeline("SkinnedMesh", mDevice, mRenderPass, mSwapchainExtent, sk))
        {
            std::cerr << "[VKRenderer] Failed pipeline: SkinnedMesh\n";
            return false;
        }

        VKPipelineDesc skCW = sk;
        skCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

        if (!mPipelines.CreatePipeline("SkinnedMesh_CW", mDevice, mRenderPass, mSwapchainExtent, skCW))
        {
            std::cerr << "[VKRenderer] Failed pipeline: SkinnedMesh_CW\n";
            return false;
        }

        // 本体で深度を書き、輪郭はその深度を参照する。
        VKPipelineDesc skAlpha = sk;
        skAlpha.blendMode = VKPipelineDesc::BlendMode::Alpha;
        if (!mPipelines.CreatePipeline("SkinnedMesh_Alpha", mDevice, mRenderPass, mSwapchainExtent, skAlpha))
        {
            return false;
        }

        skAlpha.frontFace = VK_FRONT_FACE_CLOCKWISE;
        skAlpha.depthWrite = false;
        if (!mPipelines.CreatePipeline("SkinnedMesh_Alpha_CW", mDevice, mRenderPass, mSwapchainExtent, skAlpha))
        {
            return false;
        }

        // 残像用：加算合成、深度は読むだけで書かない
        VKPipelineDesc skAdd = sk;
        skAdd.blendMode  = VKPipelineDesc::BlendMode::Additive;
        skAdd.depthWrite = false;

        if (!mPipelines.CreatePipeline("SkinnedMesh_Add", mDevice, mRenderPass, mSwapchainExtent, skAdd))
        {
            std::cerr << "[VKRenderer] Failed pipeline: SkinnedMesh_Add\n";
            return false;
        }
    }

    // Particle
    {
        VKPipelineDesc particle = toy::VKPipelinePresets::MakeParticle(base);
        if (!mPipelines.CreatePipeline("Particle", mDevice, mRenderPass, mSwapchainExtent, particle))
        {
            std::cerr << "[VKRenderer] Failed pipeline: Particle\n";
            return false;
        }
        particle.blendMode = VKPipelineDesc::BlendMode::Alpha;
        if (!mPipelines.CreatePipeline("Particle_Alpha", mDevice, mRenderPass, mSwapchainExtent, particle))
        {
            std::cerr << "[VKRenderer] Failed pipeline: Particle_Alpha\n";
            return false;
        }
    }

    //==========================================================
    // 2) Shadow(RenderPass/Extent) 用パイプライン
    //==========================================================
    if (mShadowRenderPass != VK_NULL_HANDLE && mShadowExtent.width > 0 && mShadowExtent.height > 0)
    {
        // ShadowMesh + ShadowMesh_CW
        {
            VKPipelineDesc sd = toy::VKPipelinePresets::MakeShadowMesh(base);

            sd.cullMode = VK_CULL_MODE_BACK_BIT;
            sd.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowMesh", mDevice, mShadowRenderPass, mShadowExtent, sd))
            {
                std::cerr << "[VKRenderer] Failed pipeline: ShadowMesh\n";
                return false;
            }

            VKPipelineDesc sdCW = sd;
            sdCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowMesh_CW", mDevice, mShadowRenderPass, mShadowExtent, sdCW))
            {
                std::cerr << "[VKRenderer] Failed pipeline: ShadowMesh_CW\n";
                return false;
            }
        }

        // ShadowSkinned + ShadowSkinned_CW
        {
            VKPipelineDesc sd = toy::VKPipelinePresets::MakeShadowSkinnedMesh(base);

            sd.cullMode = VK_CULL_MODE_BACK_BIT;
            sd.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowSkinned", mDevice, mShadowRenderPass, mShadowExtent, sd))
            {
                std::cerr << "[VKRenderer] Failed pipeline: ShadowSkinned\n";
                return false;
            }

            VKPipelineDesc sdCW = sd;
            sdCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowSkinned_CW", mDevice, mShadowRenderPass, mShadowExtent, sdCW))
            {
                std::cerr << "[VKRenderer] Failed pipeline: ShadowSkinned_CW\n";
                return false;
            }
        }
    }

    return true;
}

bool VKRenderer::BuildShadowPipelinesOnly()
{
    // .h に mEnableShadow が無いので、存在チェックだけで判定する
    if (mShadowRenderPass == VK_NULL_HANDLE || mShadowExtent.width == 0 || mShadowExtent.height == 0)
    {
        return true; // 影がまだ無い/無効ならスキップ
    }

    const std::string base = mShaderPath + "VK/spv/"; // Vulkan 用のコンパイル済みシェーダー

    // シャドウパス専用のレンダーパスと描画サイズでパイプラインを作成する。
    if (!mPipelines.CreatePipeline("ShadowMesh", mDevice, mShadowRenderPass, mShadowExtent,
                                   VKPipelinePresets::MakeShadowMesh(base)))
    {
        return false;
    }

    if (!mPipelines.CreatePipeline("ShadowSkinned", mDevice, mShadowRenderPass, mShadowExtent,
                                   VKPipelinePresets::MakeShadowSkinnedMesh(base)))
    {
        return false;
    }

    return true;
}

} // namespace toy
