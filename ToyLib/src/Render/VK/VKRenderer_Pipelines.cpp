//======================================================================
// Render/VK/VKRenderer_Pipelines.cpp
//  通常描画と影生成のパイプラインを構築する。
//  影用の深度形式に合わせ、影生成に必要なパイプラインだけを再構築できる。
//======================================================================
#include "Utils/Log.h"
#include "Render/VK/VKRenderer.h"

#include "Engine/Core/Application.h"
#include "Render/RenderBackendState.h"
#include "Render/VK/Pipeline/VKPipelinePresets.h"
#include "Render/VK/VKSceneRenderTarget.h"
#include "Render/VK/VKUtil.h"

#include <SDL3/SDL_vulkan.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <set>
#include <vector>

namespace toy
{

//--------------------------------------------------------------
bool VKRenderer::BuildDefaultPipelines()
{
    const std::string base = mShaderPath + "VK/spv/";

    //==========================================================
    // swapchain recreate 等で呼ばれるので、古い pipeline を確実に破棄
    //==========================================================
    mPipelines.DestroyAll();

    // Skinned palette(set=2)の VkDescriptorSet も古い setLayout に紐づいたまま残ってしまうため、
    // ここで破棄する（破棄しないと次回 AcquireSkinnedSet() が解放済み layout の
    // DescriptorSet を vkUpdateDescriptorSets してクラッシュする）
    DestroySkinnedSlots();

    // "PostEffectMid"(2段目用パイプライン)も mPipelines.DestroyAll() で消えるため、
    // 次回 DrawPostEffectPass() で作り直させる
    mPostMidPipelineReady = false;

    //==========================================================
    // 1) Swapchain(Format/Extent) 用パイプライン
    //==========================================================
    const VKRenderingFormats sceneFormats{mScreen.ColorFormat(), mScreen.DepthFormat()};
    // Sprite
    {
        VKPipelineDesc sprite = toy::VKPipelinePresets::MakeSprite(base);
        if (!mPipelines.CreatePipeline("Sprite", mContext.Device(), sceneFormats, mScreen.Extent(), sprite))
        {
            toy::LogError("[VKRenderer] Failed pipeline: Sprite");
            return false;
        }
        sprite.blendMode = VKPipelineDesc::BlendMode::Additive;
        if (!mPipelines.CreatePipeline("Sprite_Add", mContext.Device(), sceneFormats, mScreen.Extent(), sprite))
        {
            toy::LogError("[VKRenderer] Failed pipeline: Sprite_Add");
            return false;
        }
    }

    // UnlitQuad
    {
        VKPipelineDesc uq = toy::VKPipelinePresets::MakeUnlitQuad(base);
        if (!mPipelines.CreatePipeline("UnlitQuad", mContext.Device(), sceneFormats, mScreen.Extent(), uq))
        {
            toy::LogError("[VKRenderer] Failed pipeline: UnlitQuad");
            return false;
        }
        auto masked = uq;
        masked.depthWrite = true;
        masked.blendMode = VKPipelineDesc::BlendMode::Opaque;
        if (!mPipelines.CreatePipeline("UnlitQuad_Mask", mContext.Device(), sceneFormats, mScreen.Extent(), masked))
        {
            toy::LogError("[VKRenderer] Failed pipeline: UnlitQuad_Mask");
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
            if (!mPipelines.CreatePipeline(state.name, mContext.Device(), sceneFormats, mScreen.Extent(), mesh))
            {
                toy::LogError("[VKRenderer] Failed pipeline: %s", state.name);
                return false;
            }
        }
        uq.blendMode = VKPipelineDesc::BlendMode::Additive;
        if (!mPipelines.CreatePipeline("UnlitQuad_Add", mContext.Device(), sceneFormats, mScreen.Extent(), uq))
        {
            toy::LogError("[VKRenderer] Failed pipeline: UnlitQuad_Add");
            return false;
        }
    }

    // UnlitWire
    {
        VKPipelineDesc wire = toy::VKPipelinePresets::MakeUnlitWire(base);
        if (!mPipelines.CreatePipeline("UnlitWire", mContext.Device(), sceneFormats, mScreen.Extent(), wire))
        {
            toy::LogError("[VKRenderer] Failed pipeline: UnlitWire");
            return false;
        }
        wire.depthWrite = false;
        if (!mPipelines.CreatePipeline("UnlitWire_NoDepthWrite", mContext.Device(), sceneFormats, mScreen.Extent(), wire))
        {
            return false;
        }
    }

    // Mesh + Mesh_CW
    {
        VKPipelineDesc mesh = toy::VKPipelinePresets::MakeMesh(base);

        mesh.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        mesh.cullMode = VK_CULL_MODE_BACK_BIT;

        if (!mPipelines.CreatePipeline("Mesh", mContext.Device(), sceneFormats, mScreen.Extent(), mesh))
        {
            toy::LogError("[VKRenderer] Failed pipeline: Mesh");
            return false;
        }

        VKPipelineDesc meshNoCull = mesh;
        meshNoCull.cullMode = VK_CULL_MODE_NONE;
        if (!mPipelines.CreatePipeline("Mesh_NoCull", mContext.Device(), sceneFormats, mScreen.Extent(), meshNoCull))
        {
            return false;
        }

        VKPipelineDesc meshCW = mesh;
        meshCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

        if (!mPipelines.CreatePipeline("Mesh_CW", mContext.Device(), sceneFormats, mScreen.Extent(), meshCW))
        {
            toy::LogError("[VKRenderer] Failed pipeline: Mesh_CW");
            return false;
        }

        auto ocean = VKPipelinePresets::MakeOcean(base);
        if (!mPipelines.CreatePipeline("Ocean", mContext.Device(), sceneFormats, mScreen.Extent(), ocean))
        {
            toy::LogError("[VKRenderer] Failed pipeline: Ocean");
            return false;
        }
    }

    // RenderSurface
    {
        VKPipelineDesc surf = toy::VKPipelinePresets::MakeRenderSurface(base);

        surf.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        surf.cullMode = VK_CULL_MODE_BACK_BIT;

        if (!mPipelines.CreatePipeline("RenderSurface", mContext.Device(), sceneFormats, mScreen.Extent(), surf))
        {
            toy::LogError("[VKRenderer] Failed pipeline: RenderSurface");
            return false;
        }

        // 必要になったら CW 版も追加可能
        // VKPipelineDesc surfCW = surf;
        // surfCW.frontFace = VK_FRONT_FACE_CLOCKWISE;
        // if (!mPipelines.CreatePipeline("RenderSurface_CW", mContext.Device(), sceneFormats, mScreen.Extent(), surfCW))
        // {
        //     return false;
        // }
    }

    // SkyDome
    {
        VKPipelineDesc sky = toy::VKPipelinePresets::MakeSkyDome(base);
        if (!mPipelines.CreatePipeline("SkyDome", mContext.Device(), sceneFormats, mScreen.Extent(), sky))
        {
            toy::LogError("[VKRenderer] Failed pipeline: SkyDome");
            return false;
        }
    }

    // WeatherOverlay
    {
        VKPipelineDesc ov = toy::VKPipelinePresets::MakeWeatherOverlay(base);
        if (!mPipelines.CreatePipeline("WeatherOverlay", mContext.Device(), sceneFormats, mScreen.Extent(), ov))
        {
            toy::LogError("[VKRenderer] Failed pipeline: WeatherOverlay");
            return false;
        }
    }

    // WeatherOverlayAdd
    {
        VKPipelineDesc ovAdd = toy::VKPipelinePresets::MakeWeatherOverlayAdd(base);
        if (!mPipelines.CreatePipeline("WeatherOverlayAdd", mContext.Device(), sceneFormats, mScreen.Extent(), ovAdd))
        {
            toy::LogError("[VKRenderer] Failed pipeline: WeatherOverlayAdd");
            return false;
        }
    }

    // Fade
    {
        VKPipelineDesc fade = toy::VKPipelinePresets::MakeFade(base);
        if (!mPipelines.CreatePipeline("Fade", mContext.Device(), sceneFormats, mScreen.Extent(), fade))
        {
            toy::LogError("[VKRenderer] Failed pipeline: Fade");
            return false;
        }
    }

    // PostEffect
    {

        VKPipelineDesc post = toy::VKPipelinePresets::MakePostEffect(base);
        if (!mPipelines.CreatePipeline("PostEffect", mContext.Device(), sceneFormats, mScreen.Extent(), post))
        {
            toy::LogError("[VKRenderer] Failed pipeline: PostEffect");
            return false;
        }

        VKPipeline* pipe = mPipelines.Get("PostEffect");
        if (!pipe || !pipe->IsValid())
        {
            toy::LogError("[VKRenderer] Invalid pipeline after create: PostEffect");
            return false;
        }
    }

    // SkinnedMesh + SkinnedMesh_CW
    {
        VKPipelineDesc sk = toy::VKPipelinePresets::MakeSkinnedMesh(base);

        sk.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        sk.cullMode = VK_CULL_MODE_BACK_BIT;

        if (!mPipelines.CreatePipeline("SkinnedMesh", mContext.Device(), sceneFormats, mScreen.Extent(), sk))
        {
            toy::LogError("[VKRenderer] Failed pipeline: SkinnedMesh");
            return false;
        }

        VKPipelineDesc skCW = sk;
        skCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

        if (!mPipelines.CreatePipeline("SkinnedMesh_CW", mContext.Device(), sceneFormats, mScreen.Extent(), skCW))
        {
            toy::LogError("[VKRenderer] Failed pipeline: SkinnedMesh_CW");
            return false;
        }

        // 本体で深度を書き、輪郭はその深度を参照する。
        VKPipelineDesc skAlpha = sk;
        skAlpha.blendMode = VKPipelineDesc::BlendMode::Alpha;
        if (!mPipelines.CreatePipeline("SkinnedMesh_Alpha", mContext.Device(), sceneFormats, mScreen.Extent(), skAlpha))
        {
            return false;
        }

        skAlpha.frontFace = VK_FRONT_FACE_CLOCKWISE;
        skAlpha.depthWrite = false;
        if (!mPipelines.CreatePipeline("SkinnedMesh_Alpha_CW", mContext.Device(), sceneFormats, mScreen.Extent(), skAlpha))
        {
            return false;
        }

        // 残像用：加算合成、深度は読むだけで書かない
        VKPipelineDesc skAdd = sk;
        skAdd.blendMode  = VKPipelineDesc::BlendMode::Additive;
        skAdd.depthWrite = false;

        if (!mPipelines.CreatePipeline("SkinnedMesh_Add", mContext.Device(), sceneFormats, mScreen.Extent(), skAdd))
        {
            toy::LogError("[VKRenderer] Failed pipeline: SkinnedMesh_Add");
            return false;
        }
    }

    if (!mPipelines.CreatePipeline("PointCloud", mContext.Device(), sceneFormats, mScreen.Extent(),
                                   VKPipelinePresets::MakePointCloud(base)))
        return false;

    // Particle
    {
        VKPipelineDesc particle = toy::VKPipelinePresets::MakeParticle(base);
        if (!mPipelines.CreatePipeline("Particle", mContext.Device(), sceneFormats, mScreen.Extent(), particle))
        {
            toy::LogError("[VKRenderer] Failed pipeline: Particle");
            return false;
        }
        particle.blendMode = VKPipelineDesc::BlendMode::Alpha;
        if (!mPipelines.CreatePipeline("Particle_Alpha", mContext.Device(), sceneFormats, mScreen.Extent(), particle))
        {
            toy::LogError("[VKRenderer] Failed pipeline: Particle_Alpha");
            return false;
        }
    }

    //==========================================================
    // 2) Shadow(Format/Extent) 用パイプライン
    //==========================================================
    if (mShadowDepthFormat != VK_FORMAT_UNDEFINED && mShadowExtent.width > 0 && mShadowExtent.height > 0)
    {
        // ShadowMesh + ShadowMesh_CW
        {
            VKPipelineDesc sd = toy::VKPipelinePresets::MakeShadowMesh(base);

            sd.cullMode = VK_CULL_MODE_BACK_BIT;
            sd.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowMesh", mContext.Device(), {VK_FORMAT_UNDEFINED, mShadowDepthFormat}, mShadowExtent, sd))
            {
                toy::LogError("[VKRenderer] Failed pipeline: ShadowMesh");
                return false;
            }

            VKPipelineDesc sdCW = sd;
            sdCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowMesh_CW", mContext.Device(), {VK_FORMAT_UNDEFINED, mShadowDepthFormat}, mShadowExtent, sdCW))
            {
                toy::LogError("[VKRenderer] Failed pipeline: ShadowMesh_CW");
                return false;
            }
        }

        // ShadowSkinned + ShadowSkinned_CW
        {
            VKPipelineDesc sd = toy::VKPipelinePresets::MakeShadowSkinnedMesh(base);

            sd.cullMode = VK_CULL_MODE_BACK_BIT;
            sd.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowSkinned", mContext.Device(), {VK_FORMAT_UNDEFINED, mShadowDepthFormat}, mShadowExtent, sd))
            {
                toy::LogError("[VKRenderer] Failed pipeline: ShadowSkinned");
                return false;
            }

            VKPipelineDesc sdCW = sd;
            sdCW.frontFace = VK_FRONT_FACE_CLOCKWISE;

            if (!mPipelines.CreatePipeline("ShadowSkinned_CW", mContext.Device(), {VK_FORMAT_UNDEFINED, mShadowDepthFormat}, mShadowExtent, sdCW))
            {
                toy::LogError("[VKRenderer] Failed pipeline: ShadowSkinned_CW");
                return false;
            }
        }
    }

    return true;
}

bool VKRenderer::BuildShadowPipelinesOnly()
{
    // .h に mEnableShadow が無いので、存在チェックだけで判定する
    if (mShadowDepthFormat == VK_FORMAT_UNDEFINED || mShadowExtent.width == 0 || mShadowExtent.height == 0)
    {
        return true; // 影がまだ無い/無効ならスキップ
    }

    const std::string base = mShaderPath + "VK/spv/"; // Vulkan 用のコンパイル済みシェーダー

    // シャドウパス専用の深度形式と描画サイズでパイプラインを作成する。
    if (!mPipelines.CreatePipeline("ShadowMesh", mContext.Device(), {VK_FORMAT_UNDEFINED, mShadowDepthFormat}, mShadowExtent,
                                   VKPipelinePresets::MakeShadowMesh(base)))
    {
        return false;
    }

    if (!mPipelines.CreatePipeline("ShadowSkinned", mContext.Device(), {VK_FORMAT_UNDEFINED, mShadowDepthFormat}, mShadowExtent,
                                   VKPipelinePresets::MakeShadowSkinnedMesh(base)))
    {
        return false;
    }

    return true;
}

} // namespace toy
