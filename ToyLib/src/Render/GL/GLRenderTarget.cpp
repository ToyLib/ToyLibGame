#include "Render/GL/GLTextureGPU.h"
//======================================================================
// GLRenderTarget.cpp
//======================================================================
#include "Utils/Log.h"
#include "Render/GL/GLRenderTarget.h"

#include "Asset/Material/Texture.h"
#include "glad/glad.h"


namespace toy {

GLRenderTarget::~GLRenderTarget()
{
    Unload();
}

//==============================================================================
// Unload
//------------------------------------------------------------------------------
void GLRenderTarget::Unload()
{
    // 呼び出し側で GL context current を保証すること
    if (mDepthRBO != 0)
    {
        glDeleteRenderbuffers(1, &mDepthRBO);
        mDepthRBO = 0;
    }
    if (mFBO != 0)
    {
        glDeleteFramebuffers(1, &mFBO);
        mFBO = 0;
    }

    if (mColorTex)
    {
        // カラー画像は共有されるため、ここでは描画先が持つ参照だけを解放する。
        mColorTex.reset();
    }

    mW = 0;
    mH = 0;
}

//==============================================================================
// Create
//------------------------------------------------------------------------------
bool GLRenderTarget::Create(int w, int h)
{
    if (w <= 0 || h <= 0)
    {
        toy::LogError("[GLRenderTarget] Create failed: invalid size %dx%d", w, h);
        return false;
    }

    // 既に作られている場合は作り直す（リーク防止）
    if (mFBO != 0 || mDepthRBO != 0 || mColorTex)
    {
        Unload();
    }

    mW = w;
    mH = h;

    auto fail = [&](const char* msg)
    {
        toy::LogError("[GLRenderTarget] %s", msg);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        Unload();
        return false;
    };

    // ---------------------------------------------------------
    // FBO
    // ---------------------------------------------------------
    glGenFramebuffers(1, &mFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, mFBO);

    // ---------------------------------------------------------
    // Color attachment (RGBA8)
    // ---------------------------------------------------------
    mColorTex = std::make_shared<Texture>();
    mColorTex->CreateRenderColorRGBA8(w, h);

    const auto colorID = GLTextureGPU::NativeID(*mColorTex);
    if (!colorID)
    {
        return fail("CreateRenderColorRGBA8 failed");
    }

    // GL は VK と異なりキャプチャ描画時にY反転を行わないため、
    // テクスチャ側にフラグを立てて消費側（Sprite/RenderSurface等）で自動補正させる。
    mColorTex->SetCaptureFlippedY(true);

    glFramebufferTexture2D(GL_FRAMEBUFFER,
                           GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D,
                           colorID,
                           0);

    // ---------------------------------------------------------
    // Depth/Stencil RBO
    // ---------------------------------------------------------
    glGenRenderbuffers(1, &mDepthRBO);
    glBindRenderbuffer(GL_RENDERBUFFER, mDepthRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);

    glFramebufferRenderbuffer(GL_FRAMEBUFFER,
                              GL_DEPTH_STENCIL_ATTACHMENT,
                              GL_RENDERBUFFER,
                              mDepthRBO);

    // ---------------------------------------------------------
    // Check complete
    // ---------------------------------------------------------
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        return fail("FBO incomplete");
    }

    // restore
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

//==============================================================================
// Bind
//------------------------------------------------------------------------------
void GLRenderTarget::Bind()
{
    glBindFramebuffer(GL_FRAMEBUFFER, mFBO);
    glViewport(0, 0, mW, mH);
}

//==============================================================================
// Unbind
//------------------------------------------------------------------------------
void GLRenderTarget::Unbind()
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

//==============================================================================
// Resize
//------------------------------------------------------------------------------
bool GLRenderTarget::Resize(int w, int h)
{
    // サイズ同じなら何もしない（重要：無駄な再生成防止）
    if (w == mW && h == mH)
    {
        return true;
    }

    return Create(w, h);
}

} // namespace toy
