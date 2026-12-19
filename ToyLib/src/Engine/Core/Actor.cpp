#include "Engine/Core/Application.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Component.h"

#include <algorithm>
#include <memory>

namespace toy {

//=============================================================================
// Lifecycle
//=============================================================================

//-------------------------------------------------------------
// コンストラクタ
//-------------------------------------------------------------
Actor::Actor(Application* a)
    : mApp(a)
{
}

//-------------------------------------------------------------
// デストラクタ
//-------------------------------------------------------------
Actor::~Actor()
{
    mHandleSlot.reset();
}

ActorHandle Actor::GetHandle()
{
    if (mStatus == State::Dead)
    {
        return {};
    }
    // 最初の取得時にだけ参照先を用意する。同じ Actor のハンドルはこの参照先を共有する。
    if (!mHandleSlot)
    {
        mHandleSlot = std::make_shared<ActorHandle::Slot>(ActorHandle::Slot{this});
    }
    return ActorHandle(mHandleSlot);
}

Actor* ActorHandle::Resolve() const
{
    const auto slot = mSlot.lock();
    return slot ? slot->actor : nullptr;
}

//=============================================================================
// Transform (dirty / recompute)
//=============================================================================

//-------------------------------------------------------------
// ワールド行列を再計算する必要があることを通知
//-------------------------------------------------------------
void Actor::SetPosition(const Vector3& pos)
{
    mPosition = pos;
    if (mPositionBoundsXZ)
    {
        const auto& bounds = *mPositionBoundsXZ;
        mPosition.x = std::clamp(mPosition.x, bounds.min.x, bounds.max.x);
        mPosition.z = std::clamp(mPosition.z, bounds.min.z, bounds.max.z);
    }
    MarkWorldDirty();
}

void Actor::SetPositionBoundsXZ(const Vector3& min, const Vector3& max)
{
    mPositionBoundsXZ = PositionBoundsXZ{
        Vector3{std::min(min.x, max.x), 0.0f, std::min(min.z, max.z)},
        Vector3{std::max(min.x, max.x), 0.0f, std::max(min.z, max.z)},
    };
    SetPosition(mPosition);
}

void Actor::MarkWorldDirty()
{
    if (!mIsRecomputeWorldTransform)
    {
        mIsRecomputeWorldTransform = true;
    }
}

//-------------------------------------------------------------
// ワールド行列の再計算（dirty のときのみ）
// ・SRT から WorldTransform を構築
// ・Pose を合成して RenderWorldTransform を更新
// ・Component に OnUpdateWorldTransform() を通知
//-------------------------------------------------------------
void Actor::ComputeWorldTransform()
{
    if (!mIsRecomputeWorldTransform)
    {
        return;
    }

    // SRT（Scale → Rotate → Translate）
    Matrix4 local = Matrix4::CreateScale(mScale);
    local *= Matrix4::CreateFromQuaternion(mRotation);
    local *= Matrix4::CreateTranslation(mPosition);

    mWorldTransform = local;

    // Pose を反映（描画用）
    Matrix4 poseMatrix = Matrix4::CreateFromQuaternion(mPoseRotation);
    mRenderWorldTransform = poseMatrix * mWorldTransform;

    mIsRecomputeWorldTransform = false;

    // Component にワールド更新を通知
    mComponents.Visit([this](Component& comp) {
        if (mStatus != State::Dead) comp.OnUpdateWorldTransform();
        return mStatus != State::Dead;
    });
}

//=============================================================================
// Update
//=============================================================================

//-------------------------------------------------------------
// 毎フレーム更新
//-------------------------------------------------------------
void Actor::Update(float deltaTime)
{
    if (mStatus != State::Active)
    {
        return;
    }

    // 派生 Actor の処理
    UpdateActor(deltaTime);
    if (mStatus != State::Active) return;

    // Component の更新
    mComponents.Visit([&](Component& comp) {
        if (comp.IsTickEnabled()) comp.Update(deltaTime);
        return mStatus == State::Active;
    });
    if (mStatus == State::Dead) return;

    // Transform の確定（必要な場合のみ）
    ComputeWorldTransform();
}

void Actor::ProcessInput(const InputState& state)
{
    if (mStatus != State::Active) return;
    mComponents.Visit([&](Component& comp) {
        if (comp.IsTickEnabled()) comp.ProcessInput(state);
        return mStatus == State::Active;
    });
    if (mStatus == State::Active) ActorInput(state);
}

void Actor::RemoveComponent(Component* component)
{
    mComponents.Remove(component);
}

//=============================================================================
// Orientation helpers
//=============================================================================

//-------------------------------------------------------------
// Forward ベクトルを指定して回転を設定（Yaw のみ）
//-------------------------------------------------------------
void Actor::SetForward(const Vector3& dir)
{
    // Y 成分を無視して XZ 平面に投影
    Vector3 flatDir(dir.x, 0.0f, dir.z);

    if (flatDir.LengthSq() == 0.0f)
    {
        return;
    }

    flatDir = Vector3::Normalize(flatDir);

    // Z 前・X 右 前提で Yaw を算出
    float yaw = std::atan2(flatDir.x, flatDir.z);

    Quaternion rot =
        Quaternion::FromEulerDegrees(Vector3(0.0f, yaw, 0.0f));

    SetRotation(rot);
}

} // namespace toy
