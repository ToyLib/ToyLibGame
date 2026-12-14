#include "KitPrefab/Humanoid.h"
#include "KitBehavior/MovementUtil.h"

#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Asset/AssetManager.h"
#include "Render/IRenderer.h"
#include "Render/LightingManager.h"
#include "Graphics/Billboard/TextBillboardComponent.h"
#include "Graphics/Mesh/SkeletalMeshComponent.h"
#include "Physics/ColliderComponent.h"
#include "Physics/PhysWorld.h"
#include "Physics/GravityComponent.h"
#include "Movement/DirMoveComponent.h"
#include "Movement/OrbitMoveComponent.h"
#include "Camera/OrbitCameraComponent.h"
#include "Camera/FollowCameraComponent.h"
#include "Audio/SoundComponent.h"

#include <algorithm>
#include <cmath>

namespace toy::kit {

//-----------------------------------------------------------------------------
Humanoid::Humanoid(toy::Application* app, const HumanoidDesc& desc)
    : Prefab(app)
    , mDesc(desc)
    , mHp(desc.maxHp)
{
    SetupMesh(desc);
    SetupCollider(desc);

    if (desc.enableAttackCollider)
    {
        SetupAttackCollider(desc);
    }

    OnCollision().Connect([this](const CollisionEvent& e) { HandleCollision(e); });

    SetupGravity(desc);

    if (desc.enablePlayerControl || desc.enableLockOnCombat)
    {
        SetupMove();
        SetupCamera(desc);
    }

    if (desc.enableVision || desc.enableLockOnCombat)
    {
        SetupSensor(desc.visionFovDeg, desc.visionMaxDist, desc.visionFilter,
                    desc.visionRequireLOS, desc.visionNearDist, desc.enableLockOnCombat);
    }

    SetupFootstep(desc);

    if (!desc.displayName.empty())
    {
        mNameBoard = SetupNameBoard(GetNameBoardText(), desc.fontPath, desc.fontSize,
                                    desc.nameYOffset, desc.nameColor);
    }
    SetupTargetSprites(desc.candidateTexture, desc.lockedTexture);
    SetupAmbientSound(desc.ambientSound, desc.ambientSoundVolume);
    SetupSpeechText(desc.speechText, desc.speechFontPath, desc.speechFontSize, desc.speechColor);
}

//=============================================================================
// Interface
//=============================================================================
void Humanoid::SetVisible(bool visible)
{
    if (mMesh) mMesh->SetVisible(visible);
}

void Humanoid::SetCollisionEnabled(bool enabled)
{
    if (mCollider) mCollider->SetEnabled(enabled);
}

void Humanoid::Jump()
{
    if (mGravity) mGravity->Jump();
}

bool Humanoid::IsGrounded() const
{
    return mGravity && mGravity->IsGrounded();
}

float Humanoid::GetVerticalVelocity() const
{
    return mGravity ? mGravity->GetVelocityY() : 0.0f;
}

bool Humanoid::IsMoving() const
{
    return mActiveMove &&
           (mActiveMove->GetForwardSpeed() != 0.0f ||
            mActiveMove->GetRightSpeed()   != 0.0f ||
            mActiveMove->GetAngularSpeed() != 0.0f);
}

void Humanoid::PlayAnimation(int clipIndex, toy::AnimFlags flags)
{
    if (mMesh) mMesh->GetAnimPlayer()->Play(clipIndex, true, flags);
}

void Humanoid::PlayAnimationBlend(int clipIndex, float blendDuration, toy::AnimFlags flags)
{
    if (!mMesh) return;
    auto* anim = mMesh->GetAnimPlayer();
    anim->PlayBlend(anim->GetAnimID(), clipIndex, blendDuration, flags);
}

void Humanoid::SetTrailStyle(const toy::TrailStyle& style)
{
    if (mMesh) mMesh->SetTrailStyle(style);
}

void Humanoid::PlayAnimationOnce(int clipIndex, int returnClipIndex, toy::AnimFlags flags)
{
    if (mMesh) mMesh->GetAnimPlayer()->PlayOnce(clipIndex, returnClipIndex, flags);
}

void Humanoid::PlayAnimationOnce(int clipIndex, toy::AnimFlags flags)
{
    if (!mMesh) return;
    auto* anim = mMesh->GetAnimPlayer();
    anim->PlayOnce(clipIndex, anim->GetLoopAnimID(), flags);
}

bool Humanoid::IsPlayingAnimationOnce() const
{
    return mMesh && mMesh->GetAnimPlayer()->IsPlayingOnce();
}

void Humanoid::SetAnimPlayRate(float rate)
{
    if (mMesh) mMesh->GetAnimPlayer()->SetPlayRate(rate);
}

std::string Humanoid::GetNameBoardText() const
{
    if (mDesc.maxHp <= 0 || !mDesc.showHpOnNameBoard) return mDesc.displayName;

    return mDesc.displayName + "  HP " + std::to_string(mHp) + "/" + std::to_string(mDesc.maxHp);
}

void Humanoid::TakeDamage(int amount)
{
    ApplyDamage(amount, Vector3::Zero);
}

void Humanoid::Heal(int amount)
{
    if (mDesc.maxHp <= 0 || amount <= 0) return;

    mHp = std::min(mHp + amount, mDesc.maxHp);
    if (mNameBoard) mNameBoard->SetText(GetNameBoardText());
}

bool Humanoid::IsPlayerTeamBody() const
{
    const uint32_t flags = toy::C_PLAYER_TEAM | toy::C_BODY;
    return mCollider && mCollider->GetEnabled() && (mCollider->GetFlags() & flags) == flags;
}

bool Humanoid::IsEnemyTeamBody() const
{
    const uint32_t flags = toy::C_ENEMY_TEAM | toy::C_HURTBOX;
    return mCollider && mCollider->GetEnabled() && (mCollider->GetFlags() & flags) == flags;
}

void Humanoid::ApplyDamage(int amount, const Vector3& hitDirection, TargetHandle attacker)
{
    const char* name = mDesc.displayName.empty() ? "(unnamed)" : mDesc.displayName.c_str();

    if (mDesc.maxHp <= 0)
    {
        // HP未設定のキャラは検知確認用ログのみ（従来動作のまま）
		std::cout << "[Humanoid] " << name << " took " << amount << " damage" << std::endl;
        return;
    }

    if (!IsActive() || amount <= 0 || mHp <= 0) return;

    const int appliedDamage = std::min(amount, mHp);
    mHp -= appliedDamage;
    if (mNameBoard) mNameBoard->SetText(GetNameBoardText());
	std::cout << "[Humanoid] " << name << " took " << amount << " damage (HP " << mHp << "/" << mDesc.maxHp << ")" << (mHp == 0 ? " - defeated" : "") << std::endl;
    mOnDamaged.Emit(DamageEvent{appliedDamage, mHp, hitDirection, attacker});
}

void Humanoid::StartHitStop(float duration)
{
    if (!mMesh || duration <= 0.0f) return;

    // 同時に複数体へ命中しても停止時間は加算しない。
    mHitStopRemaining = std::max(mHitStopRemaining, duration);
    mMesh->GetAnimPlayer()->Pause(true);
    if (mActiveMove) mActiveMove->SetIsMovable(false);
}

void Humanoid::StartKnockback(Vector3 direction, float distance, float duration)
{
    direction.y = 0.0f;
    if (direction.LengthSq() < Math::NearZeroEpsilon || distance <= 0.0f || duration <= 0.0f) return;
    direction.Normalize();
    mKnockbackOffset = direction * distance;
    mKnockbackDuration = duration;
    mKnockbackRemaining = duration;
}

void Humanoid::UpdateKnockback(float deltaTime)
{
    if (mKnockbackRemaining <= 0.0f || deltaTime <= 0.0f) return;

    // 残り時間の二乗の差で減速させ、接地補正後の現在位置に加算する。
    const float before = mKnockbackRemaining / mKnockbackDuration;
    mKnockbackRemaining = std::max(0.0f, mKnockbackRemaining - deltaTime);
    const float after = mKnockbackRemaining / mKnockbackDuration;
    const Vector3 step = mKnockbackOffset * (before * before - after * after);
    if (!MoveUntilWall(step)) mKnockbackRemaining = 0.0f;
}

// 壁で移動を打ち切った場合は false。高さは重力と接地処理に任せる。
bool Humanoid::MoveUntilWall(Vector3 step)
{
    step.y = 0.0f;
    if (step.LengthSq() < 1.0e-10f) return true;

    const auto box = mCollider->GetBoundingVolume()->GetWorldAABB();
    const Vector3 center = (box.min + box.max) * 0.5f;
    const Vector3 extent = (box.max - box.min) * 0.5f;
    Vector3 direction = step;
    direction.Normalize();
    const float radius = std::fabs(direction.x) * extent.x + std::fabs(direction.z) * extent.z;
    Vector3 hitPos, normal;
    if (GetApp()->GetPhysWorld()->RayHitWallEx(center, center + step + direction * radius,
                                               toy::C_WALL, GetActor(), 0.707f, hitPos, normal))
    {
        step = direction * std::max(0.0f, (hitPos - center).Length() - radius);
        SetPosition(GetPosition() + step);
        return false;
    }
    SetPosition(GetPosition() + step);
    return true;
}

void Humanoid::PlayAttack(int clipIndex, int returnClipIndex, AttackTiming timing, toy::AnimFlags flags)
{
    if (!mMesh) return;

    PlayAnimationOnce(clipIndex, returnClipIndex, flags);
    const auto* anim = mMesh->GetAnimPlayer();
    if (anim->GetAnimID() != clipIndex || anim->IsLooping()) return;

    mMovable = false;
    mAttackClip = clipIndex;
    mAttackTiming = timing;
    BeginAttackMovement();
    mAttackActiveEmitted = false;
    SetAttackColliderActive(false);
}

void Humanoid::BeginAttackMovement()
{
    mApproachOffset = Vector3::Zero;
    mLastAttackProgress = 0.0f;
    if (!IsTargetLocked() || !mTargetCollider || !mAttackCollider || mAttackTiming.maxApproach <= 0.0f) return;

    mAttackOrigin = GetPosition();
    const Vector3 target = mTargetCollider->GetOwner()->GetPosition();
    FaceTowardPointXZ(*this, target);
    const Vector3 direction = DirectionTowardPointXZ(*this, target);

    // 相手の手前側の面と攻撃判定の先端が少し重なる間合いまで詰める。
    const auto box = mTargetCollider->GetBoundingVolume()->GetOBB();
    const float extent = std::fabs(Vector3::Dot(direction, box->axisX)) * box->radius.x
                       + std::fabs(Vector3::Dot(direction, box->axisZ)) * box->radius.z;
    const float nearSide = extent + Vector3::Dot(target - box->pos, direction);
    const float reach = mAttackCollider->GetBoundingVolume()->GetAABB()->max.z * GetScale();
    const float range = std::clamp(reach + nearSide - 0.1f, 0.0f, std::max(0.0f, mAttackTiming.attackRange));
    const float distance = GetDistanceXZ(*this, target);
    mApproachOffset = direction * std::clamp(distance - range, 0.0f, mAttackTiming.maxApproach);
}

void Humanoid::UpdateAttackMovement(float progress)
{
    if (mApproachOffset.LengthSq() == 0.0f || progress <= mLastAttackProgress) return;

    const float previous = mLastAttackProgress;
    mLastAttackProgress = progress;
    const float start = mAttackTiming.hitStart;
    const float end = mAttackTiming.hitEnd;

    // 入力時に決めた地点へ進む。壁に当たったら、その場で踏み込みを終了する。
    if (previous < start)
    {
        const float fraction = (std::min(progress, start) - previous) / (start - previous);
        const Vector3 step = (mAttackOrigin + mApproachOffset - GetPosition()) * fraction;
        if (!MoveUntilWall(step))
        {
            mApproachOffset = GetPosition() - mAttackOrigin;
            mApproachOffset.y = 0.0f;
        }
    }

    if (progress <= end) return;
    const float from = std::max(previous, end);
    const float remaining = (1.0f - progress) / (1.0f - from);
    const float ratio = std::clamp(mAttackTiming.returnRatio, 0.0f, 1.0f);
    const Vector3 destination = mAttackOrigin + mApproachOffset * (1.0f - ratio);
    if (!MoveUntilWall((destination - GetPosition()) * (1.0f - remaining * remaining)))
    {
        mApproachOffset = Vector3::Zero;
    }
}

void Humanoid::StopAttacking()
{
    mAttackClip = -1;
    SetAttackColliderActive(false);
}

bool Humanoid::IsAttackColliderActive() const
{
    return mAttackCollider && mAttackCollider->GetEnabled();
}

void Humanoid::SetAttackColliderActive(bool active)
{
    if (mAttackCollider) mAttackCollider->SetEnabled(active);
}

bool Humanoid::TryLockOnTarget()
{
    if (IsTargetLocked()) return true;
    if (!mDesc.enableLockOnCombat || !HasSensor() || mAttackClip >= 0) return false;

    if (mTargetCollider) EnterFreeMode();
    RefreshCandidates(true);
    if (mCandidates.empty()) return false;

    mSelectedTarget = FindInitialTarget();
    CommitSelectedTarget();
    return IsTargetLocked();
}

void Humanoid::SelectNextTarget() // R1: 右へ
{
    if (!mDesc.enableLockOnCombat || !HasSensor() || mPlayMode == PlayMode::Retargeting || IsUnavailableTarget(mTargetCollider)) return;
    RefreshCandidates();
    if (mCandidates.empty()) return;

    if (mSelectedTarget == NO_TARGET)
    {
        mSelectedTarget = FindInitialTarget();
    }
    else if (mSelectedTarget < static_cast<int>(mCandidates.size()) - 1)
    {
        ++mSelectedTarget;
    }
    CommitSelectedTarget();
}

void Humanoid::SelectPrevTarget() // L1: 左へ
{
    if (!mDesc.enableLockOnCombat || !HasSensor() || mPlayMode == PlayMode::Retargeting || IsUnavailableTarget(mTargetCollider)) return;
    RefreshCandidates();
    if (mCandidates.empty()) return;

    if (mSelectedTarget == NO_TARGET)
    {
        mSelectedTarget = FindInitialTarget();
    }
    else if (mSelectedTarget > 0)
    {
        --mSelectedTarget;
    }
    CommitSelectedTarget();
}

void Humanoid::ReleaseTarget()
{
    EnterFreeMode();
}

//=============================================================================
// セットアップ
//=============================================================================
void Humanoid::SetupMesh(const HumanoidDesc& desc)
{
    mMesh = GetActor()->CreateComponent<toy::SkeletalMeshComponent>(desc.meshDrawOrder);

    auto mesh = GetApp()->GetAssetManager()->GetMesh(desc.model, desc.isRightHanded);
    mMesh->SetMesh(mesh);
    TrackLifecycleMesh(mMesh);

    if (!desc.cancelRootTranslationBone.empty())
    {
        mesh->SetCancelRootTranslation(true);
        mesh->SetCancelNodeName(desc.cancelRootTranslationBone);
    }

    mMesh->SetToonRender(desc.toonRender);
    mMesh->SetContourFactor(desc.contourFactor);
    mMesh->SetContourColor(desc.contourColor);
    mMesh->SetYawOffset(Math::ToRadians(desc.yawOffsetDeg));
    mMesh->SetLocalScale(desc.scale);
    mMesh->SetLocalPositon(desc.meshOffset);
}

void Humanoid::SetupCollider(const HumanoidDesc& desc)
{
    mCollider = GetActor()->CreateComponent<toy::ColliderComponent>();
    mCollider->GetBoundingVolume()->ComputeFromMeshComponent(mMesh);
    mCollider->GetBoundingVolume()->AdjustBoundingBox(desc.colliderOffset * desc.scale, desc.colliderScale);
    mCollider->SetFlags(desc.colliderFlags);
    mCollider->SetEnabled(true);

    TrackCollider(mCollider);
}

void Humanoid::SetupAttackCollider(const HumanoidDesc& desc)
{
    mAttackCollider = GetActor()->CreateComponent<toy::ColliderComponent>();
    mAttackCollider->GetBoundingVolume()->ComputeFromMeshComponent(mMesh);
    mAttackCollider->GetBoundingVolume()->AdjustBoundingBox(desc.attackColliderOffset * desc.scale, desc.attackColliderScale);

    // 本体と同じチームフラグ + C_HITBOX。相手の識別（フレンドリーファイア防止）は
    // HandleCollision 側でチームフラグを見て行う。
    const uint32_t team = desc.colliderFlags & (toy::C_PLAYER_TEAM | toy::C_ENEMY_TEAM);
    mAttackCollider->SetFlags(team | toy::C_HITBOX);
    mAttackCollider->SetDamage(desc.attackDamage);

    // 攻撃モーション中だけ SetAttackColliderActive(true) で有効化する
    mAttackCollider->SetEnabled(false);
}

void Humanoid::SetupGravity(const HumanoidDesc& desc)
{
    if (!desc.useGravity) return;

    mGravity = GetActor()->CreateComponent<toy::GravityComponent>();
    mGravity->SetEnableGroundPose(desc.enableGroundPose);
    mGravity->SetGravityAccel(desc.gravityAccel);
    mGravity->SetJumpSpeed(desc.jumpSpeed);

    TrackGravity(mGravity);
}

void Humanoid::SetupMove()
{
    mDirMove   = GetActor()->CreateComponent<toy::DirMoveComponent>();
    mOrbitMove = GetActor()->CreateComponent<toy::OrbitMoveComponent>();

    mDirMove->SetIsMovable(true);
    mOrbitMove->SetIsMovable(false);
    mActiveMove = mDirMove;
}

void Humanoid::SetupCamera(const HumanoidDesc& desc)
{
    mFollowCamera = GetActor()->CreateComponent<toy::FollowCameraComponent>();
    mOrbitCamera  = GetActor()->CreateComponent<toy::OrbitCameraComponent>();

    mOrbitCamera->SetFreezeYInAir(desc.freezeCameraYInAir);
    mFollowCamera->SetFreezeYInAir(desc.freezeCameraYInAir);

    // どちらをアクティブにするかは Game Logic が OnPlayModeChanged() を
    // 受けて判断・実行する（Humanoid はカメラ切換えの実行責務を持たない）。
}

void Humanoid::SetupFootstep(const HumanoidDesc& desc)
{
    if (desc.footstepSound.empty()) return;

    mFootstepSound = GetActor()->CreateComponent<toy::SoundComponent>();
    mFootstepSound->SetSound(desc.footstepSound);
    mFootstepSound->SetVolume(desc.footstepVolume);
    mFootstepSound->Enable3DSound(true);
}

//=============================================================================
// 毎フレーム処理
//=============================================================================
void Humanoid::OnUpdate(float deltaTime)
{
    mPreviousHitboxes.swap(mCurrentHitboxes);
    mCurrentHitboxes.clear();

    // ヒットストップ中でも撃破済みの相手を外す。再選択まではカメラを維持する。
    if (IsUnavailableTarget(mTargetCollider))
    {
        // 強制退場は撃破ではないので、別の敵に勝手にロックを移さない。
        const bool defeated = FromActor(mTargetCollider->GetOwner())->IsDefeated();
        EnterFreeMode();
        if (defeated && mDesc.autoRetargetOnDefeat) mPlayMode = PlayMode::Retargeting;
    }

    if (IsHitStopping())
    {
        if (deltaTime < mHitStopRemaining)
        {
            mHitStopRemaining -= deltaTime;
            return;
        }
        deltaTime -= mHitStopRemaining;
        mHitStopRemaining = 0.0f;
        mMesh->GetAnimPlayer()->Pause(false);
    }
    UpdateKnockback(deltaTime);
    UpdateMovableRecovery();

    if (mDesc.enableLockOnCombat) SearchTarget(deltaTime);
    if (mDesc.enablePlayerControl || mDesc.enableLockOnCombat) UpdateMode();
    UpdateFootstepSound();
}

//-----------------------------------------------------------------------------
// Prefab を持たない Actor も従来どおり選択可能。
bool Humanoid::IsUnavailableTarget(toy::ColliderComponent* collider)
{
    const auto* target = collider ? FromActor(collider->GetOwner()) : nullptr;
    return target && (!target->IsActive() || target->IsDefeated());
}

// 入力時にも候補を更新し、前回の索敵後に倒れた敵を左右切り替えで選ばない。
void Humanoid::RefreshCandidates(bool limitToLockRange)
{
    const auto hits = GetSensorHits();
    mCandidates.clear();

    for (const auto& h : hits)
    {
        auto* col = h.collider;
        if (!col || !col->GetEnabled() || IsUnavailableTarget(col)) continue;
        if (limitToLockRange)
        {
            const Vector3 offset = col->GetOwner()->GetPosition() - GetPosition();
            if (offset.LengthSq() > mDesc.lockBreakDist * mDesc.lockBreakDist) continue;
        }

        const Vector3 pos    = col->GetCenterPosition();
        const auto     scInfo = GetApp()->GetRenderer()->WorldToScreen(pos);

        const float x = scInfo.virtualScreen.x;
        const float y = scInfo.virtualScreen.y;

        // WorldToScreen の失敗値対策（NaN/Inf・(0,0)近傍を除外）
        if (!std::isfinite(x) || !std::isfinite(y)) continue;
        if (std::fabs(x) < 1e-4f && std::fabs(y) < 1e-4f) continue;

        // 同じ Actor は一度だけ並べる。検知順が変わってもロック中の部位を優先する。
        const auto duplicate = std::find_if(mCandidates.begin(), mCandidates.end(),
            [col](const TargetInfo& item) { return item.collider->GetOwner() == col->GetOwner(); });
        if (duplicate != mCandidates.end())
        {
            if (col != mTargetCollider) continue;
            mCandidates.erase(duplicate);
        }

        TargetInfo info;
        info.collider  = col;
        info.screenPos = scInfo.virtualScreen;

        auto itr = mCandidates.begin();
        for (; itr != mCandidates.end(); ++itr)
        {
            if (info.screenPos.x < itr->screenPos.x) break;
        }
        mCandidates.insert(itr, info);
    }

    // ロック中ターゲットが候補に残っているか
    mSelectedTarget = NO_TARGET;
    for (int i = 0; i < static_cast<int>(mCandidates.size()); ++i)
    {
        if (mCandidates[i].collider == mTargetCollider)
        {
            mTargetCollider->SetTargetState(toy::TargetState::Locked);
            mSelectedTarget = i;
            break;
        }
    }
}

void Humanoid::SearchTarget(float deltaTime)
{
    // 踏み込みから戻り切った位置で、新しい候補との距離を比較する。
    if (mPlayMode == PlayMode::Retargeting)
    {
        if (mAttackClip >= 0) return;
        if (!TryLockOnTarget()) EnterFreeMode();
        return;
    }

    RefreshCandidates();
    if (!mTargetCollider)
    {
        mLockLostTime = 0.0f;
        return;
    }

    // 解除条件：攻撃中(!mMovable)は見失い猶予を進めない。距離が遠すぎれば即解除。
    const bool inAttackLock = !mMovable;

    const Vector3 d      = mTargetCollider->GetOwner()->GetPosition() - GetPosition();
    const float   distSq = d.x * d.x + d.y * d.y + d.z * d.z;
    const float   breakSq = mDesc.lockBreakDist * mDesc.lockBreakDist;
    const bool    tooFar  = (distSq > breakSq);

    const bool stillInCandidates = (mSelectedTarget != NO_TARGET);

    if (stillInCandidates)
    {
        mLockLostTime = 0.0f;
    }
    else if (!inAttackLock)
    {
        mLockLostTime += deltaTime;
    }

    if (tooFar || (!inAttackLock && mLockLostTime > mDesc.lockLostGraceSec))
    {
        EnterFreeMode();
        mLockLostTime = 0.0f;
    }
}

int Humanoid::FindInitialTarget() const
{
    if (!mDesc.preferNearestLockOnTarget)
    {
        return static_cast<int>(mCandidates.size()) / 2;
    }

    const Vector3 playerPosition = GetPosition();
    const auto distanceSquared = [&playerPosition](const TargetInfo& target)
    {
        const Vector3 offset = target.collider->GetOwner()->GetPosition() - playerPosition;
        return offset.x * offset.x + offset.y * offset.y + offset.z * offset.z;
    };
    const auto nearest = std::min_element(mCandidates.begin(), mCandidates.end(),
        [&distanceSquared](const TargetInfo& left, const TargetInfo& right)
        {
            return distanceSquared(left) < distanceSquared(right);
        });
    return static_cast<int>(nearest - mCandidates.begin());
}

void Humanoid::CommitSelectedTarget()
{
    if (mSelectedTarget == NO_TARGET) return;

    if (mTargetCollider)
    {
        mTargetCollider->SetTargetState(toy::TargetState::Candidate);
    }

    mTargetCollider = mCandidates[mSelectedTarget].collider;
    if (mTargetCollider)
    {
        mTargetCollider->SetTargetState(toy::TargetState::Locked);
    }

    mPlayMode     = PlayMode::Locked;
    mLockLostTime = 0.0f;
}

void Humanoid::EnterFreeMode()
{
    if (mTargetCollider)
    {
        mTargetCollider->SetTargetState(IsUnavailableTarget(mTargetCollider)
            ? toy::TargetState::None : toy::TargetState::Candidate);
    }
    if (mOrbitMove) mOrbitMove->SetCenterActor(nullptr);
    mTargetCollider = nullptr;
    mSelectedTarget = NO_TARGET;
    mPlayMode = PlayMode::Free;
    mLockLostTime = 0.0f;
}

//-----------------------------------------------------------------------------
// UpdateMode
//  Locked中かつターゲットありのときだけロックオン移動。それ以外は Free へ
//  戻す（元仕様のまま）。攻撃中ロック(mMovable)は、アクティブな
//  MoveComponent 側にだけ反映する。
//  Free/Locked が実際に「何を意味するか」（カメラ切換え等）は関知せず、
//  モードが変わった事実だけを OnPlayModeChanged() で通知する。
//-----------------------------------------------------------------------------
void Humanoid::UpdateMode()
{
    // 再選択待ちの間は Free を通知せず、次の相手へ直接切り替える。
    if (mPlayMode == PlayMode::Retargeting)
    {
        mOrbitMove->SetIsMovable(false);
        mDirMove->SetIsMovable(false);
        return;
    }

    const bool locked = (mPlayMode == PlayMode::Locked && mTargetCollider != nullptr);

    if (locked)
    {
        mDirMove->SetIsMovable(false);

        mOrbitMove->SetCenterActor(mTargetCollider->GetOwner());
        mOrbitMove->SetIsMovable(IsMovable());
        mActiveMove = mOrbitMove;
    }
    else
    {
        mOrbitMove->SetIsMovable(false);
        mDirMove->SetIsMovable(IsMovable());

        mActiveMove     = mDirMove;
        mPlayMode       = PlayMode::Free;
        mTargetCollider = nullptr;
        mSelectedTarget = NO_TARGET;
        mLockLostTime   = 0.0f;
    }

    if (locked != mWasLocked || !mPlayModeEventEmitted)
    {
        mWasLocked            = locked;
        mPlayModeEventEmitted = true;
        mOnPlayModeChanged.Emit(PlayModeEvent{ locked });
    }
}

void Humanoid::UpdateMovableRecovery()
{
    if (!mMesh) return;

    const auto* anim = mMesh->GetAnimPlayer();
    if (mAttackClip >= 0)
    {
        if (mMovable || anim->GetAnimID() != mAttackClip || anim->IsLooping() || anim->IsFinished())
        {
            // PlayOnce は最終フレームで待機クリップへ戻り、進捗が0にリセットされる。
            if (!mMovable && (anim->IsLooping() || anim->IsFinished()) && mLastAttackProgress >= mAttackTiming.hitEnd)
            {
                UpdateAttackMovement(1.0f);
            }
            mAttackClip = -1;
            SetAttackColliderActive(false);
        }
        else
        {
            const float progress = anim->GetNormalizedTime();
            UpdateAttackMovement(progress);
            SetAttackColliderActive(mAttackTiming.useHitbox
                && progress >= mAttackTiming.hitStart && progress < mAttackTiming.hitEnd);
            if (!mAttackActiveEmitted && progress >= mAttackTiming.hitStart)
            {
                mAttackActiveEmitted = true;
                mOnAttackActive.Emit(AttackActiveEvent{ mAttackClip });
            }
        }
    }

    if (mMovable) return;
    if (anim->IsLooping() || anim->IsFinished())
    {
        mMovable = true;
        SetAttackColliderActive(false);
    }
}

//-----------------------------------------------------------------------------
// HandleCollision
//  自分の本体コライダーが C_HITBOX（他者の攻撃コライダー）と接触したら、
//  チームが異なる場合だけ TakeDamage を呼ぶ。フレンドリーファイア防止は
//  colliderFlags のチームビット（C_PLAYER_TEAM/C_ENEMY_TEAM）で判定する。
//-----------------------------------------------------------------------------
void Humanoid::HandleCollision(const CollisionEvent& event)
{
    toy::ColliderComponent* other = event.other;
    if (!other || !mCollider || !IsActive()) return;
    if (!other->HasFlag(toy::C_HITBOX)) return;

    const uint32_t selfTeam = mCollider->GetFlags() & (toy::C_PLAYER_TEAM | toy::C_ENEMY_TEAM);
    if (selfTeam != 0 && other->HasAnyFlag(selfTeam)) return; // 同じチームからの攻撃は無視

    // 攻撃コライダーが接触し続けている間は、一度だけダメージを適用する。
    if (std::find(mCurrentHitboxes.begin(), mCurrentHitboxes.end(), other) != mCurrentHitboxes.end()) return;
    mCurrentHitboxes.push_back(other);
    if (std::find(mPreviousHitboxes.begin(), mPreviousHitboxes.end(), other) != mPreviousHitboxes.end()) return;

    const auto body = mCollider->GetBoundingVolume()->GetWorldAABB();
    const auto hitbox = other->GetBoundingVolume()->GetWorldAABB();
    const Vector3 position(
        (std::max(body.min.x, hitbox.min.x) + std::min(body.max.x, hitbox.max.x)) * 0.5f,
        (std::max(body.min.y, hitbox.min.y) + std::min(body.max.y, hitbox.max.y)) * 0.5f,
        (std::max(body.min.z, hitbox.min.z) + std::min(body.max.z, hitbox.max.z)) * 0.5f);
    const int attackDamage = other->GetDamage();
    mOnAttackReceived.Emit(AttackReceivedEvent{other->GetOwner(), position, attackDamage});

    const int previousHp = mHp;
    Vector3 direction = GetPosition() - other->GetOwner()->GetPosition();
    direction.y = 0.0f;
    if (direction.LengthSq() < Math::NearZeroEpsilon)
    {
        direction = other->GetOwner()->GetForward();
        direction.y = 0.0f;
    }
    if (direction.LengthSq() > Math::NearZeroEpsilon) direction.Normalize();
    const auto* source = FromActor(other->GetOwner());
    const auto attackerHandle = source ? source->GetDamageSource() : TargetHandle{};
    ApplyDamage(attackDamage, direction, attackerHandle);
    if (mHp >= previousHp) return;

    auto* attacker = dynamic_cast<Humanoid*>(attackerHandle.Resolve());
    if (!attacker || attacker->mAttackCollider != other) return;
    attacker->mOnAttackHit.Emit(AttackHitEvent{GetActor(), position, previousHp - mHp, mHp});
}

void Humanoid::UpdateFootstepSound()
{
    if (!mFootstepSound) return;

    const bool airborne = (GetVerticalVelocity() != 0.0f);

    if (mMovable && !IsDefeated() && IsMoving() && !airborne)
    {
        if (!mFootstepSound->IsPlaying()) mFootstepSound->Play();
    }
    else
    {
        mFootstepSound->Stop();
    }
}

} // namespace toy::kit
