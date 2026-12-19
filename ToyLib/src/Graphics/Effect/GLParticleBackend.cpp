#include "ParticleInitial.h"
#include "Graphics/Effect/GLParticleBackend.h"

#include "Graphics/VisualComponent.h"

#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"

#include "Render/IRenderer.h"
#include "Render/RenderQueue.h"
#include "Render/RenderItem.h"
#include "Render/RenderItemPayloads.h"
#include "Render/GL/GLRenderer.h"
#include "Render/GL/GLShader.h"
#include "Render/GL/UniformNamesGL.h"

#include "Asset/Material/Texture.h"

#include "glad/glad.h"

#include <vector>
#include <cstddef>
#include <random>
#include <algorithm>
#include <iostream>

namespace toy
{

//======================================================================
// particle data
//======================================================================
struct Particle
{
    float px, py, pz;
    float vx, vy, vz;
    float life;
};

// Transform Feedback の出力と次の更新で読む頂点の間隔を一致させる。
static_assert(sizeof(Particle) == sizeof(float) * 7, "Particle layout");

// quad geometry (pos3 + normal3 + uv2)
static const float kQuadVerts[4 * 8] =
{
    -0.5f,  0.5f, 0.0f,  0,0,0,  0.0f,0.0f,
     0.5f,  0.5f, 0.0f,  0,0,0,  1.0f,0.0f,
     0.5f, -0.5f, 0.0f,  0,0,0,  1.0f,1.0f,
    -0.5f, -0.5f, 0.0f,  0,0,0,  0.0f,1.0f
};

static const unsigned int kQuadIndices[6] =
{
    2,1,0,
    0,3,2
};

//======================================================================
// ctor / dtor
//======================================================================
GLParticleBackend::GLParticleBackend(Actor* owner)
    : IParticleBackend(owner)
{
    if (auto* app = GetOwner()->GetApp())
    {
        if (auto* r = app->GetRenderer())
        {
            mUpdatePipelineName = "ParticleUpdate";
            mRenderPipelineName = "Particle";
            mUpdateShader = r->GetPipelineHandle(mUpdatePipelineName).ptrGLShader;
        }
    }
}

GLParticleBackend::~GLParticleBackend()
{
    ReleaseGL();
}

//======================================================================
// Public API
//======================================================================
void GLParticleBackend::Init(const ParticleDesc& desc)
{
    const bool needRebuild =
        (!mInitialized) || (mDesc.emission.capacity != desc.emission.capacity);

    mDesc = desc;

    mRunning = true;
    mTimeAcc = 0.0f;
    mComponentLifeAcc = 0.0f;

    if (needRebuild)
    {
        ReleaseGL();
        InitIfNeeded();
    }

    InitParticleBuffers(mDesc.emission.warmStart);
}

void GLParticleBackend::Start()
{
    mRunning = true;
}

void GLParticleBackend::Stop()
{
    mRunning = false;
}

void GLParticleBackend::Reset()
{
    mPendingHardReset = true;
    mSkipDrawFrames   = 2;
    mRunning          = false;
}

//======================================================================
// Update
//======================================================================
void GLParticleBackend::Update(float deltaTime)
{
    if (mPendingHardReset)
    {
        mPendingHardReset = false;

        if (mInitialized)
        {
            InitParticleBuffers(mDesc.emission.warmStart);
            mTimeAcc = 0.0f;
            mComponentLifeAcc = 0.0f;
        }

        mSkipDrawFrames = std::max(mSkipDrawFrames, 1);
        return;
    }

    if (!mRunning || !mInitialized)
    {
        return;
    }

    if (mDesc.emission.duration > 0.0f)
    {
        mComponentLifeAcc += deltaTime;
        if (mComponentLifeAcc >= mDesc.emission.duration)
        {
            mRunning = false;
            return;
        }
    }

    mTimeAcc += deltaTime;
    UpdateParticlesGPU(deltaTime);
}

//======================================================================
// RenderQueue
//======================================================================
void GLParticleBackend::GatherRenderItems(RenderQueue& outQueue,
                                          const VisualComponent& host)
{
    if (mSkipDrawFrames > 0)
    {
        --mSkipDrawFrames;
        return;
    }

    if (!host.IsVisible() || !mRunning)
    {
        return;
    }

    if (!mInitialized || !host.GetTexture())
    {
        return;
    }

    auto* renderer = GetOwner()->GetApp()->GetRenderer();
    if (!renderer)
    {
        return;
    }

    const Matrix4 view = renderer->GetViewMatrix();
    const Matrix4 proj = renderer->GetProjectionMatrix();
    const Matrix4 viewProj = view * proj;

    Vector3 camRight(view.mat[0][0], view.mat[1][0], view.mat[2][0]);
    Vector3 camUp   (view.mat[0][1], view.mat[1][1], view.mat[2][1]);
    camRight.Normalize();
    camUp.Normalize();

    glBindVertexArray(mRenderVAO);
    BindInstanceAttributes(CurrentSrcVBO());
    glBindVertexArray(0);

    ParticlePayload pp {};
    pp.cameraRight     = camRight;
    pp.cameraUp        = camUp;
    pp.tint = mDesc.render.tint;
    pp.opacity = mDesc.render.opacity;
    pp.particleLifeMax = mDesc.particle.lifetime;
    pp.particleSize    = mDesc.particle.size * (mDesc.render.useActorScale ? GetOwner()->GetScale() : 1.f);

    const uint32_t payloadIndex = outQueue.PushParticlePayload(pp);

    RenderItem it {};
    it.pass      = RenderPass::World;
    it.layer     = host.GetLayer();
    it.drawOrder = host.GetDrawOrder();

    it.type     = RenderItemType::Particle;

    it.depthTest  = true;
    it.depthWrite = false;
    it.blend      = mDesc.render.additive ? BlendMode::Additive : BlendMode::Alpha;
    it.cull       = CullMode::Back;
    it.frontFace  = FrontFace::CCW;

    it.pipeline    = renderer->GetPipelineHandle(mRenderPipelineName);
    it.texture.ptr = host.GetTexture().get();
    it.textureUnit = 0;

    it.world    = Matrix4::Identity;
    it.viewProj = viewProj;

    it.gpuVAO        = mRenderVAO;
    it.instanceCount = static_cast<int>(mDesc.emission.capacity);

    it.topology   = PrimitiveTopology::Triangles;
    it.indexCount = 6;

    it.payloadIndex = payloadIndex;

    outQueue.Push(it);
    
}

//======================================================================
// GL init / update
//======================================================================
void GLParticleBackend::InitIfNeeded()
{
    if (mInitialized)
    {
        return;
    }

    InitQuadGeometry();
    InitUpdateVAO();
    InitRenderVAO();

    mInitialized = true;
    mPingPong = false;
}

void GLParticleBackend::ReleaseGL()
{
    if (mUpdateVAO)
    {
        glDeleteVertexArrays(1, &mUpdateVAO);
        mUpdateVAO = 0;
    }
    if (mRenderVAO)
    {
        glDeleteVertexArrays(1, &mRenderVAO);
        mRenderVAO = 0;
    }
    if (mQuadVBO)
    {
        glDeleteBuffers(1, &mQuadVBO);
        mQuadVBO = 0;
    }
    if (mQuadIBO)
    {
        glDeleteBuffers(1, &mQuadIBO);
        mQuadIBO = 0;
    }
    if (mParticleVBO_A)
    {
        glDeleteBuffers(1, &mParticleVBO_A);
        mParticleVBO_A = 0;
    }
    if (mParticleVBO_B)
    {
        glDeleteBuffers(1, &mParticleVBO_B);
        mParticleVBO_B = 0;
    }

    mInitialized = false;
    mPingPong = false;
}

void GLParticleBackend::InitQuadGeometry()
{
    glGenBuffers(1, &mQuadVBO);
    glBindBuffer(GL_ARRAY_BUFFER, mQuadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kQuadVerts), kQuadVerts, GL_STATIC_DRAW);

    // GL_ELEMENT_ARRAY_BUFFER の結び付きは、その時点で bind 中の VAO に記録される。
    // ここで使うと直前に描画した VAO（共有の四角形など）の IBO が外れるので、
    // 転送は GL_ARRAY_BUFFER で行い、IBO としては InitRenderVAO で結び付ける
    glGenBuffers(1, &mQuadIBO);
    glBindBuffer(GL_ARRAY_BUFFER, mQuadIBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kQuadIndices), kQuadIndices, GL_STATIC_DRAW);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void GLParticleBackend::InitUpdateVAO()
{
    glGenVertexArrays(1, &mUpdateVAO);
}

void GLParticleBackend::InitRenderVAO()
{
    glGenVertexArrays(1, &mRenderVAO);
    glBindVertexArray(mRenderVAO);

    glBindBuffer(GL_ARRAY_BUFFER, mQuadVBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mQuadIBO);

    const GLsizei stride = sizeof(float) * 8;

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)(sizeof(float) * 6));

    glBindVertexArray(0);
}

void GLParticleBackend::UpdateParticlesGPU(float deltaTime)
{
    const unsigned int src = CurrentSrcVBO();
    const unsigned int dst = CurrentDstVBO();

    glBindVertexArray(mUpdateVAO);
    BindUpdateAttributes(src);

    if (!mUpdateShader)
    {
        glBindVertexArray(0);
        return;
    }

    using namespace toy::glsl;

    mUpdateShader->SetActive();
    mUpdateShader->SetFloatUniform(ParticleUpdate::DeltaTime, deltaTime);
    mUpdateShader->SetFloatUniform(ParticleUpdate::Time,      mTimeAcc);
    mUpdateShader->SetFloatUniform(ParticleUpdate::LifeMax,   mDesc.particle.lifetime);

    const Matrix4 actorWorld = GetOwner()->GetWorldTransform();
    const Vector3 emitterWorld = mDesc.emission.worldSpaceOffset
        ? actorWorld.GetTranslation() + mDesc.emission.offset
        : Vector3::Transform(mDesc.emission.offset, actorWorld);
    mUpdateShader->SetVectorUniform(ParticleUpdate::EmitterPos, emitterWorld);

    mUpdateShader->SetIntUniform  (ParticleUpdate::Mode,    (int)mDesc.mode);
    mUpdateShader->SetFloatUniform(ParticleUpdate::Gravity, mDesc.motion.gravity);
    mUpdateShader->SetFloatUniform(ParticleUpdate::Lift,    mDesc.motion.lift);
    mUpdateShader->SetFloatUniform(ParticleUpdate::Spread,  mDesc.motion.spread);
    mUpdateShader->SetFloatUniform(ParticleUpdate::SpawnRate,    mDesc.emission.rate);
    mUpdateShader->SetFloatUniform(ParticleUpdate::SpawnRampSec, mDesc.emission.ramp);
    
    
    mUpdateShader->SetVectorUniform("uWind", mDesc.motion.wind);
    if (mDesc.mode == ParticleMode::SnowField)
    {
        Vector3 fieldCenter = emitterWorld;
        if (mDesc.field.followCamera)
        {
            if (auto* renderer = GetOwner()->GetApp()->GetRenderer())
            {
                fieldCenter = renderer->GetInvViewMatrix().GetTranslation();
            }
        }

        mUpdateShader->SetVectorUniform("uFieldCenter", fieldCenter);
        mUpdateShader->SetVectorUniform("uFieldExtent", mDesc.field.extent);
        mUpdateShader->SetIntUniform   ("uRespawnTop",  mDesc.field.respawnTop ? 1 : 0);
    }

    glEnable(GL_RASTERIZER_DISCARD);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, dst);

    glBeginTransformFeedback(GL_POINTS);
    glDrawArrays(GL_POINTS, 0, (GLsizei)mDesc.emission.capacity);
    glEndTransformFeedback();

    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 0);
    glDisable(GL_RASTERIZER_DISCARD);
    glBindVertexArray(0);

    mPingPong = !mPingPong;
}

void GLParticleBackend::BindUpdateAttributes(unsigned int srcVBO)
{
    glBindBuffer(GL_ARRAY_BUFFER, srcVBO);
    const GLsizei stride = sizeof(Particle);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(Particle, px));

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(Particle, vx));

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(Particle, life));
}

void GLParticleBackend::BindInstanceAttributes(unsigned int srcVBO)
{
    glBindBuffer(GL_ARRAY_BUFFER, srcVBO);
    const GLsizei stride = sizeof(Particle);

    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(Particle, px));
    glVertexAttribDivisor(3, 1);

    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(Particle, life));
    glVertexAttribDivisor(4, 1);
}

unsigned int GLParticleBackend::CurrentSrcVBO() const
{
    return mPingPong ? mParticleVBO_B : mParticleVBO_A;
}

unsigned int GLParticleBackend::CurrentDstVBO() const
{
    return mPingPong ? mParticleVBO_A : mParticleVBO_B;
}

void GLParticleBackend::InitParticleBuffers(bool warmStart)
{
    auto init = particle::Initial<Particle>(mDesc, *GetOwner(), warmStart);

    if (!mParticleVBO_A)
    {
        glGenBuffers(1, &mParticleVBO_A);
    }
    if (!mParticleVBO_B)
    {
        glGenBuffers(1, &mParticleVBO_B);
    }

    glBindBuffer(GL_ARRAY_BUFFER, mParticleVBO_A);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(sizeof(Particle) * init.size()),
                 init.data(),
                 GL_STREAM_DRAW);

    glBindBuffer(GL_ARRAY_BUFFER, mParticleVBO_B);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(sizeof(Particle) * init.size()),
                 init.data(),
                 GL_STREAM_DRAW);

    glBindBuffer(GL_ARRAY_BUFFER, 0);

    mPingPong = false;
}

} // namespace toy
