#include "Render/GL/GLRenderer.h"
#include "Render/GL/GLRenderTarget.h"

#include "Render/LightingManager.h"
#include "Render/GL/GLShader.h"
#include "Asset/Geometry/VertexArray.h"

#include "Asset/Material/Texture.h"
#include "Render/GL/UniformNamesGL.h"

// GL
#include "glad/glad.h"

namespace toy {

//==============================================================================
// GL state apply
//  - RenderItem が要求する描画状態を OpenGL に反映
//==============================================================================
void GLRenderer::ApplyState(const RenderItem& it)
{
    // depth test
    if (it.depthTest)
    {
        glEnable(GL_DEPTH_TEST);
    }
    else
    {
        glDisable(GL_DEPTH_TEST);
    }

    // depth func
    if (it.type == RenderItemType::SkyDome)
    {
        glDepthFunc(GL_LEQUAL);
    }
    else
    {
        glDepthFunc(GL_LESS);
    }

    // depth write
    glDepthMask(it.depthWrite ? GL_TRUE : GL_FALSE);

    // blend
    if (it.blend == BlendMode::Opaque)
    {
        glDisable(GL_BLEND);
    }
    else
    {
        glEnable(GL_BLEND);

        if (it.blend == BlendMode::Additive)
        {
            glBlendFunc(GL_ONE, GL_ONE);
        }
        else
        {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
    }

    // cull
    if (it.cull == CullMode::None)
    {
        glDisable(GL_CULL_FACE);
    }
    else
    {
        glEnable(GL_CULL_FACE);
        glCullFace(it.cull == CullMode::Back ? GL_BACK : GL_FRONT);
    }

    // front face
    // NOTE: VK は SceneCapture 描画でも viewport.height を負値にして正立させており
    //       front face を反転していない。GL 側だけ反転すると VK と culling 結果が
    //       食い違い、地面などが欠けて背景色(フォグ色)が透けて見える原因になるため
    //       ここでは反転しない（VK と同じ仕様に統一）。
    glFrontFace(it.frontFace == FrontFace::CCW ? GL_CCW : GL_CW);

    // color mask (default)
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
}

//==============================================================================
// Helpers (cpp internal)
//==============================================================================

namespace {

inline bool ValidateGeometryForDraw(const RenderItem& it)
{
    const bool isParticle = (it.type == RenderItemType::Particle);

    if (!isParticle)
    {
        if (!it.geometry.ptr) return false;

        const bool hasElements = (it.indexCount  > 0);
        const bool hasArrays   = (it.vertexCount > 0);
        if (!hasElements && !hasArrays) return false;
    }
    else
    {
        if (it.gpuVAO == 0 || it.instanceCount <= 0 || it.indexCount <= 0)
        {
            return false;
        }
    }

    return true;
}

inline void SetCommonUniforms(IRenderer& r,
                              const RenderItem& it,
                              RenderPass pass,
                              int cascadeIndex)
{
    auto* sh = it.pipeline.ptrGLShader;
    if (!sh) return;

    using namespace toy::glsl;

    //========================================================
    // World/UI : contract(v1)
    //  - viewProj は SceneUBO（binding=1）経由で供給される
    //  - Object::World のみ per-draw で設定する
    //========================================================
    if (pass == RenderPass::World || pass == RenderPass::UI)
    {
        sh->SetMatrixUniform(Object::World, it.world);
        return;
    }

    //========================================================
    // Shadow : contract(v2)
    //  - lightVP は ShadowSceneUBO（binding=2）経由で供給される
    //  - Object::World のみ per-draw で設定する
    //========================================================
    if (pass == RenderPass::Shadow)
    {
        sh->SetMatrixUniform(Object::World, it.world);
        return;
    }
}
inline void DrawDefaultGeometry_GL(IRenderer& r, const RenderItem& it)
{
    if (it.type == RenderItemType::Particle)
    {
        glBindVertexArray(it.gpuVAO);

        glDrawElementsInstanced(
            GL_TRIANGLES,
            it.indexCount,
            GL_UNSIGNED_INT,
            nullptr,
            it.instanceCount);

        glBindVertexArray(0);

        r.AddDrawCall();
        return;
    }

    it.geometry.ptr->SetActive();

    GLenum mode = GL_TRIANGLES;
    switch (it.topology)
    {
        case PrimitiveTopology::Triangles: mode = GL_TRIANGLES; break;
        case PrimitiveTopology::Lines:     mode = GL_LINES;     break;
        default:                           mode = GL_TRIANGLES; break;
    }

    if (it.indexCount > 0)
    {
        glDrawElements(mode, it.indexCount, GL_UNSIGNED_INT, nullptr);
    }
    else
    {
        glDrawArrays(mode, 0, it.vertexCount);
    }

    r.AddDrawCall();
}

} // unnamed namespace

//==============================================================================
// DrawItem
//==============================================================================

void GLRenderer::DrawItem(const RenderItem& it, RenderPass pass, int cascadeIndex)
{
    if (!ValidateGeometryForDraw(it)) return;

    ApplyState(it);

    if (!it.pipeline.ptrGLShader) return;
    it.pipeline.ptrGLShader->SetActive();

    SetCommonUniforms(*this, it, pass, cascadeIndex);

    if (it.dispatch)
    {
        const bool alreadyDrawn = it.dispatch(*this, it, pass, cascadeIndex);
        if (alreadyDrawn) return;
    }

    DrawDefaultGeometry_GL(*this, it);
}


//==============================================================================
// Frame begin/end
//==============================================================================

bool GLRenderer::BeginFrame()
{
    BeginPolylineFrame(0);
    const bool usePost = (mPost.stage0.type != PostEffectType::None) ||
                          (mPost.stage1.type != PostEffectType::None);

    if (usePost)
    {
        if (!mSceneRT ||
            mSceneRT->GetWidth()  != (int)mScreenWidth ||
            mSceneRT->GetHeight() != (int)mScreenHeight)
        {
            if (mSceneRT)
            {
                mSceneRT->Unload();
            }
            mSceneRT = std::make_shared<GLRenderTarget>();
            if (!mSceneRT->Create((int)mScreenWidth, (int)mScreenHeight))
            {
                std::cerr << "[GLRenderer] BeginFrame: SceneRT create failed\n";
                mSceneRT.reset();
            }
        }

        mSceneRT->Bind();
    }
    else
    {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, (GLsizei)mScreenWidth, (GLsizei)mScreenHeight);
    }

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    
    return true;
}

void GLRenderer::EndFrame()
{
    // ★Vsync待ちはSDL_GL_SwapWindow()内で発生する(SDL_GL_SetSwapInterval(1)時)。
    //   VKRenderer同様、待ち時間をmFrameWaitTimeMsに記録し、Application側で
    //   RenderTimeMsから除外できるようにする。
    Uint64 swapBegin = SDL_GetPerformanceCounter();

    SDL_GL_SwapWindow(mWindow);

    Uint64 swapEnd = SDL_GetPerformanceCounter();
    mFrameWaitTimeMs = static_cast<float>((swapEnd - swapBegin) * 1000.0
                        / static_cast<double>(SDL_GetPerformanceFrequency()));
}

//==============================================================================
// Shadow light matrices
//  - カメラ/ライトの現在状態から各カスケードの lightVP を計算する。
//  - BuildFrameQueues() がシャドウキャスターのカリング判定に使うため、
//    DrawShadowPass() より前（BuildFrameQueues 冒頭）で呼ばれる。
//==============================================================================
void GLRenderer::UpdateShadowLightMatrices()
{
    //---------------------------------------------------------
    // Light camera
    //---------------------------------------------------------
    Vector3 camCenter = mInvView.GetTranslation() + mInvView.GetZAxis() * 30.0f;
    Vector3 lightDir  = mLightingManager->GetLightDirection();
    Vector3 lightPos  = camCenter - lightDir * 50.0f;

    Matrix4 lightView = Matrix4::CreateLookAt(lightPos, camCenter, Vector3::UnitY);

    //---------------------------------------------------------
    // Texel Snapping
    //---------------------------------------------------------
    {
        float orthoW = mShadowOrthoWidth;
        float orthoH = mShadowOrthoHeight;

        float texelSizeX = orthoW / static_cast<float>(mShadowFBOWidth);
        float texelSizeY = orthoH / static_cast<float>(mShadowFBOHeight);

        Vector3 origin = lightView.GetTranslation();

        origin.x = std::floor(origin.x / texelSizeX) * texelSizeX;
        origin.y = std::floor(origin.y / texelSizeY) * texelSizeY;

        lightView.SetTranslation(origin);
    }

    //---------------------------------------------------------
    // Cascade sizes
    //---------------------------------------------------------
    const float orthoW[kShadowCascadeCount] =
    {
        mShadowOrthoWidth,
        mShadowOrthoWidth * 4.0f
    };

    const float orthoH[kShadowCascadeCount] =
    {
        mShadowOrthoHeight,
        mShadowOrthoHeight * 4.0f
    };

    for (int i = 0; i < kShadowCascadeCount; ++i)
    {
        Matrix4 lightProj = Matrix4::CreateOrtho(
            orthoW[i],
            orthoH[i],
            mShadowNear,
            mShadowFar);

        mLightSpaceMatrix[i] = lightView * lightProj;
    }
}

//==============================================================================
// Shadow pass
//==============================================================================
void GLRenderer::DrawShadowPass()
{
    GLint prevFBO = 0;
    GLint prevVP[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFBO);
    glGetIntegerv(GL_VIEWPORT, prevVP);

    //---------------------------------------------------------
    // Shadow pass state
    //---------------------------------------------------------
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    // Vulkan 相当の depth bias
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.75f, 1.25f);

    // depth のみ書く
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);

    //---------------------------------------------------------
    // Render cascades
    //  - mLightSpaceMatrix[i] は UpdateShadowLightMatrices()（BuildFrameQueues 内）で計算済み
    //---------------------------------------------------------
    for (int i = 0; i < kShadowCascadeCount; ++i)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, mShadowFBO[i]);
        glViewport(0, 0, (GLsizei)mShadowFBOWidth, (GLsizei)mShadowFBOHeight);

        glClear(GL_DEPTH_BUFFER_BIT);

        // ShadowSceneUBO（binding=2）にこのカスケードの lightVP を供給する
        UploadShadowUBO(mLightSpaceMatrix[i]);

        DrawBucket_Shadow(mBuckets.shadowCaster[i], i);
    }

    //---------------------------------------------------------
    // Restore state
    //---------------------------------------------------------
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    glDisable(GL_POLYGON_OFFSET_FILL);

    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFBO);
    glViewport(prevVP[0], prevVP[1], prevVP[2], prevVP[3]);
}

void GLRenderer::RestoreAfterShadowPass()
{
    glViewport(0, 0, (GLsizei)mScreenWidth, (GLsizei)mScreenHeight);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);

    glDisable(GL_STENCIL_TEST);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // シャドウパス終了後に SceneUBO をアップロードする。
    // ここで行う理由:
    //   - mLightSpaceMatrix[] が DrawShadowPass() 内で確定する
    //   - DrawSkyPass / DrawWorldPass より前に必ず呼ばれる
    //   - シャドウ無効時も RestoreAfterShadowPass() は呼ばれる
    UploadSceneUBO();
}


//================================= =============================================
// Individual passes
//==============================================================================

void GLRenderer::DrawSkyPass()
{
    if (mBuckets.sky.empty()) return;

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_FALSE);

    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);

    DrawBucket_World(mBuckets.sky);

    glDepthMask(GL_TRUE);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}


void GLRenderer::DrawWorldPass()
{
    // 2) WORLD OPAQUE
    {
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);

        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);

        glDisable(GL_BLEND);

        DrawBucket_World(mBuckets.worldOpaque);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    // 3) WORLD EFFECT (PRE)
    {
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);

        glDisable(GL_CULL_FACE);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        DrawBucket_World(mBuckets.effectPre);

        glDepthMask(GL_TRUE);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);
    }

    // 4) WORLD TRANSPARENT
    {
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        DrawBucket_World(mBuckets.worldTransparent);

        glDepthMask(GL_TRUE);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);
    }

    // 5) WORLD EFFECT (OVERLAY)
    {
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);

        glDisable(GL_CULL_FACE);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        DrawBucket_World(mBuckets.effectOverlay);

        glDepthMask(GL_TRUE);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);
    }
}
void GLRenderer::DrawOverlayScreenPass()
{
    if (mBuckets.overlayScreen.empty()) return;

    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    DrawBucket_World(mBuckets.overlayScreen);

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
}

void GLRenderer::DrawFadePass()
{
    if (!mEnableFade) return;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    auto sh = GetShader("Fade");
    if (!sh) return;

    sh->SetActive();
    sh->SetVectorUniform("uColor", mFadeColor);
    sh->SetFloatUniform("uAlpha", mFadeAlpha);

    if (!mFullScreenQuad)
    {
        return;
    }
    mFullScreenQuad->SetActive();
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);

    glDisable(GL_BLEND);
}
void GLRenderer::DrawUIPass()
{
    if (mBuckets.ui.empty()) return;

    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    DrawBucket_World(mBuckets.ui);

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
}

void GLRenderer::DrawPostEffectPass()
{
    if (!mSceneRT) return;

    auto sceneTex = mSceneRT->GetColorTexture();
    if (!sceneTex) return;

    // 有効なステージだけを順番に並べる（最大2段）
    const PostEffectStage* stages[2] = { nullptr, nullptr };
    int stageCount = 0;
    if (mPost.stage0.type != PostEffectType::None) stages[stageCount++] = &mPost.stage0;
    if (mPost.stage1.type != PostEffectType::None) stages[stageCount++] = &mPost.stage1;
    if (stageCount == 0) return;

    auto sh = GetShader("PostEffect");
    if (!sh) return;

    if (!mFullScreenQuad) return;

    using namespace toy::glsl;

    const float timeSec = (float)SDL_GetTicks() * 0.001f;

    std::shared_ptr<Texture> input = sceneTex;

    for (int i = 0; i < stageCount; ++i)
    {
        const bool isLast = (i == stageCount - 1);

        if (isLast)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, (GLsizei)mScreenWidth, (GLsizei)mScreenHeight);
        }
        else
        {
            // 2段目の入力となる中間RenderTarget
            if (!mPostMidRT ||
                mPostMidRT->GetWidth()  != (int)mScreenWidth ||
                mPostMidRT->GetHeight() != (int)mScreenHeight)
            {
                if (mPostMidRT)
                {
                    mPostMidRT->Unload();
                }
                mPostMidRT = std::make_shared<GLRenderTarget>();
                if (!mPostMidRT->Create((int)mScreenWidth, (int)mScreenHeight))
                {
                    std::cerr << "[GLRenderer] DrawPostEffectPass: mid RT create failed\n";
                    mPostMidRT.reset();
                    return;
                }
            }
            mPostMidRT->Bind();
        }

        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);

        sh->SetActive();

        input->SetActive(0);
        sh->SetTextureUniform(Post::SceneTex, 0);

        sh->SetIntUniform  (Post::PostType,   (int)stages[i]->type);
        sh->SetFloatUniform(Post::Intensity,  stages[i]->intensity);
        sh->SetFloatUniform(Post::Time,       timeSec);
        sh->SetIntUniform  (Post::FlipY,      0);

        mFullScreenQuad->SetActive();
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);

        if (!isLast)
        {
            input = mPostMidRT->GetColorTexture();
        }
    }

    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

//==============================================================================
// DrawToRenderTarget
//==============================================================================
void GLRenderer::DrawToRenderTarget(const SceneCaptureRequest& req)
{
    if (!req.rt)
    {
        return;
    }

    ChangeDebugRTT();

    //==========================================================================
    // Save current camera state
    //==========================================================================
    const Matrix4 prevView = mViewMatrix;
    const Matrix4 prevProj = mProjectionMatrix;
    const Matrix4 prevInvV = mInvView;

    //==========================================================================
    // Save current framebuffer state
    //==========================================================================
    GLint prevFBO = 0;
    GLint prevVP[4] = {};
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFBO);
    glGetIntegerv(GL_VIEWPORT, prevVP);

    //==========================================================================
    // Save rasterizer state
    //==========================================================================
    GLboolean wasCull = glIsEnabled(GL_CULL_FACE);
    GLint prevFrontFace = GL_CCW;
    GLint prevCullFace = GL_BACK;
    glGetIntegerv(GL_FRONT_FACE, &prevFrontFace);
    glGetIntegerv(GL_CULL_FACE_MODE, &prevCullFace);

    //==========================================================================
    // Bind render target
    //==========================================================================
    req.rt->Bind();
    glViewport(0, 0,
        static_cast<GLsizei>(req.rt->GetWidth()),
        static_cast<GLsizei>(req.rt->GetHeight()));

    //==========================================================================
    // Reset GL state for SceneCapture
    //==========================================================================
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);

    //==========================================================================
    // Clear target
    //==========================================================================
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    //==========================================================================
    // Override camera
    //==========================================================================
    mViewMatrix = req.view;
    mProjectionMatrix = req.proj;
    mInvView = req.view;
    mInvView.Invert();

    //==========================================================================
    // GL は FBO も Screen と同じ Y 方向（Y=0 が下）なので clipFlipY 不要。
    // UV の上下反転は RenderSurface.frag の uFlipY（デフォルト true）が担う。
    //==========================================================================

    //==========================================================================
    // SceneCapture 用に SceneUBO をキャプチャカメラで更新する。
    // UploadSceneUBO() は通常 RestoreAfterShadowPass() で呼ばれるが、
    // DrawToRenderTarget は Shadow Pass より前に走るため、
    // ここで呼ばなければ SceneUBO には前フレームのメインカメラ viewProj が
    // 残ったままになり、ミラー内のジオメトリが正しい視点で描画されない。
    //==========================================================================
    UploadSceneUBO();

    //==========================================================================
    // SceneCapture flag（RAII で確実にリセット）
    //==========================================================================
    mIsDrawingCapture = true;
    struct CaptureGuard
    {
        bool& flag;
        CaptureGuard(bool& f) : flag(f) {}
        ~CaptureGuard() { flag = false; }
    } captureGuard(mIsDrawingCapture);

    //==========================================================================
    // Build render queues（VK 同様、呼び出し元の queue/buckets を退避してから
    // キャプチャ用に作り直す）
    //==========================================================================
    auto savedQueue   = mRenderQueue;
    auto savedBuckets = mBuckets;

    BuildFrameQueues();

    const auto& items = mRenderQueue.Items();

    auto drawBucket = [&](const std::vector<uint32_t>& bucket)
    {
        for (uint32_t idx : bucket)
        {
            if (idx >= items.size())
            {
                continue;
            }

            const RenderItem& it = items[idx];

            // UI は SceneCapture に混ぜない
            if (it.pass == RenderPass::UI || it.layer == VisualLayer::UI)
            {
                continue;
            }

            switch (it.type)
            {
                case RenderItemType::SkyDome:
                case RenderItemType::Mesh:
                case RenderItemType::SkinnedMesh:
                case RenderItemType::UnlitMesh:
                case RenderItemType::UnlitQuad:
                case RenderItemType::Particle:
                    DrawItem(it, RenderPass::World, -1);
                    break;

                // SceneCapture では除外
                case RenderItemType::Surface:
                case RenderItemType::Overlay:
                case RenderItemType::Sprite:
                case RenderItemType::Debug:
                default:
                    break;
            }
        }
    };

    //==========================================================================
    // Draw capture contents
    //==========================================================================
    if (req.drawSky)
    {
        drawBucket(mBuckets.sky);
    }

    if (req.drawWorld)
    {
        drawBucket(mBuckets.worldOpaque);
        drawBucket(mBuckets.effectPre);
        drawBucket(mBuckets.worldTransparent);
        drawBucket(mBuckets.effectOverlay);
    }

    //==========================================================================
    // Restore rasterizer state
    //==========================================================================
    if (wasCull)
    {
        glEnable(GL_CULL_FACE);
        glCullFace(prevCullFace);
    }
    else
    {
        glDisable(GL_CULL_FACE);
    }
    glFrontFace(prevFrontFace);

    //==========================================================================
    // Restore camera
    //==========================================================================
    mViewMatrix = prevView;
    mProjectionMatrix = prevProj;
    mInvView = prevInvV;

    //==========================================================================
    // Restore render queues
    //==========================================================================
    mRenderQueue = std::move(savedQueue);
    mBuckets     = std::move(savedBuckets);

    //==========================================================================
    // Restore framebuffer
    //==========================================================================
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFBO));
    glViewport(prevVP[0], prevVP[1], prevVP[2], prevVP[3]);

    ChangeDebugOnScreen();
}

} // namespace toy
