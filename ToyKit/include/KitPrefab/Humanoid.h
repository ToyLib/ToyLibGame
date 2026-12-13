#pragma once

#include "KitPrefab/Prefab.h"
#include "KitPrefab/HumanoidDesc.h"
#include "ToyLib.h"

#include <vector>

namespace toy::kit {

struct AttackTiming
{
    float hitStart;
    float hitEnd;
    float attackRange = 3.0f;
    float maxApproach = 0.0f; // 0ならその場で攻撃
    float returnRatio = 1.0f; // 実際に踏み込んだ距離のうち戻る割合
    bool  useHitbox = true;   // false: 近接判定を出さない（飛び道具・魔法）
};

//=============================================================================
// Humanoid
//  人間型キャラクターに使う基本 Prefab（設計方針 4）。
//  Player/NPC で Prefab を分けない（設計方針 4）ため、同じ Humanoid を
//  プレイヤーにも NPC にも使う。
//
//  desc.enableLockOnCombat = true のときだけ、Free/Locked 切換え・
//  追従カメラ・ロックオン（索敵/選択/解除）・足音自動再生が有効になる
//  （プレイヤーが操作する Humanoid 用）。false（既定）の NPC 用途では
//  メッシュ/コライダー/重力・名前表示・ターゲット表示スプライトだけを持ち、
//  索敵・追跡などの行動ロジックは Game Logic 側の AI が Interface
//  （SetPosition/SetRotation 等）越しに行う（設計方針 8）。
//
//  移動そのものの入力（スティック等）は内部の MoveComponent/CameraComponent が
//  自前で toy::InputState を受け取るため、Humanoid 側で中継する必要はない。
//=============================================================================
class Humanoid : public Prefab
{
public:
    Humanoid(toy::Application* app, const HumanoidDesc& desc);
    ~Humanoid() override = default;

    //-------------------------------------------------------------------
    // Interface（設計方針 6）
    //-------------------------------------------------------------------
    void SetVisible(bool visible) override;
    void SetCollisionEnabled(bool enabled) override;

    void  Jump();
    bool  IsGrounded() const;
    float GetVerticalVelocity() const;
    bool  IsMoving() const;

    void SetMovable(bool movable) { mMovable = movable; }
    bool IsMovable() const { return mMovable && !IsDefeated() && !IsHitStopping() && mKnockbackRemaining <= 0.0f; }

    void StartHitStop(float duration);
    bool IsHitStopping() const { return mHitStopRemaining > 0.0f; }
    void StartKnockback(Vector3 direction, float distance, float duration);

    void PlayAnimation(int clipIndex, toy::AnimFlags flags = toy::AnimFlags::None) override;
    void PlayAnimationBlend(int clipIndex, float blendDuration,
                            toy::AnimFlags flags = toy::AnimFlags::None) override;
    void PlayAnimationOnce(int clipIndex, int returnClipIndex, toy::AnimFlags flags = toy::AnimFlags::None);
    void PlayAnimationOnce(int clipIndex, toy::AnimFlags flags = toy::AnimFlags::None);
    bool IsPlayingAnimationOnce() const;
    void SetAnimPlayRate(float rate);
    // AnimFlags::Trail を付けて再生したときの残像の見た目
    void SetTrailStyle(const toy::TrailStyle& style);

    void TakeDamage(int amount) override;
    // HP を回復する（上限は maxHp）。HP 0 からも回復するため、
    // 撃破済みの相手を回復させてよいかは呼び出し側が判断する。
    void Heal(int amount);
    Signal<DamageEvent>& OnDamaged() { return mOnDamaged; }
    Signal<AttackHitEvent>& OnAttackHit() { return mOnAttackHit; }
    Signal<AttackReceivedEvent>& OnAttackReceived() { return mOnAttackReceived; }
    Signal<AttackActiveEvent>& OnAttackActive() { return mOnAttackActive; }
    bool IsDefeated() const override { return mDesc.maxHp > 0 && mHp <= 0; }

    // HP（HumanoidDesc::maxHp が0のままなら常に0）
    int GetHp()    const { return mHp; }
    int GetMaxHp() const { return mDesc.maxHp; }

    // 近接攻撃用コライダーの有効/無効切り替え（攻撃モーション中だけ true にする想定）
    void PlayAttack(int clipIndex, int returnClipIndex, AttackTiming timing,
                    toy::AnimFlags flags = toy::AnimFlags::None);
    void SetAttackColliderActive(bool active);
    bool IsAttackColliderActive() const;

    // ロックオン戦闘（L1/R1/B 相当）
    // 現在のロックを優先し、未選択なら範囲内の候補を初回選択ルールで選ぶ。
    bool TryLockOnTarget();
    void SelectNextTarget();
    void SelectPrevTarget();
    void ReleaseTarget();

    bool IsTargetLocked()  const { return mPlayMode == PlayMode::Locked && HasLockedTarget(); }
    bool HasLockedTarget() const { return mTargetCollider && !IsUnavailableTarget(mTargetCollider); }

    // ロック中の相手の当たり判定。ロックしていなければ nullptr。
    const toy::ColliderComponent* GetLockedTarget() const { return IsTargetLocked() ? mTargetCollider : nullptr; }

    // Free/Lockedモードが切り替わった事実の通知。これが「カメラ切換え」を
    // 意味することは Humanoid は知らない——どのカメラを有効化するかの対応付けと
    // 実行（CameraManager::SetActiveCamera）は Game Logic 側の責務とする
    // （Player/NPC 共通の Humanoid にカメラの知識を持たせすぎないため）。
    Signal<PlayModeEvent>& OnPlayModeChanged() { return mOnPlayModeChanged; }

    // Game Logic がカメラ切換えを判断する際に使う、Humanoid 自身が所有する
    // カメラ Component へのアクセス（生成できるのは Actor を持つ Prefab 側だけ
    // のため、Component の所有自体は Humanoid に残す）。
    toy::OrbitCameraComponent*  GetOrbitCamera()  const { return mOrbitCamera; }
    toy::FollowCameraComponent* GetFollowCamera() const { return mFollowCamera; }

protected:
    void OnUpdate(float deltaTime) override;

private:
    std::string GetNameBoardText() const;
    void SetupMesh(const HumanoidDesc& desc);
    void SetupCollider(const HumanoidDesc& desc);
    void SetupAttackCollider(const HumanoidDesc& desc);
    void SetupGravity(const HumanoidDesc& desc);
    void SetupMove();
    void SetupCamera(const HumanoidDesc& desc);
    void SetupCombatSensor(const HumanoidDesc& desc);
    void SetupFootstep(const HumanoidDesc& desc);

    void ApplyDamage(int amount, const Vector3& hitDirection);
    void UpdateKnockback(float deltaTime);
    void StopAttacking() override;
    bool MoveUntilWall(Vector3 step);
    void BeginAttackMovement();
    void UpdateAttackMovement(float progress);
    void HandleCollision(const CollisionEvent& event);

    static bool IsUnavailableTarget(toy::ColliderComponent* collider);
    void RefreshCandidates(bool limitToLockRange = false);
    void SearchTarget(float deltaTime);
    int FindInitialTarget() const;
    void CommitSelectedTarget();
    void EnterFreeMode();
    void UpdateMode();
    void UpdateMovableRecovery();
    void UpdateFootstepSound();

    HumanoidDesc mDesc;

    toy::SkeletalMeshComponent* mMesh           = nullptr;
    toy::ColliderComponent*     mCollider       = nullptr;
    toy::ColliderComponent*     mAttackCollider = nullptr;
    toy::GravityComponent*      mGravity        = nullptr;

    toy::DirMoveComponent*   mDirMove    = nullptr;
    toy::OrbitMoveComponent* mOrbitMove  = nullptr;
    toy::MoveComponent*      mActiveMove = nullptr;

    toy::OrbitCameraComponent*  mOrbitCamera  = nullptr;
    toy::FollowCameraComponent* mFollowCamera = nullptr;

    toy::SensorComponent* mSensor        = nullptr;
    toy::SoundComponent*  mFootstepSound = nullptr;

    static constexpr int NO_TARGET = -1;

    struct TargetInfo
    {
        toy::ColliderComponent* collider  = nullptr;
        Vector2                 screenPos = Vector2::Zero;
    };

    std::vector<TargetInfo> mCandidates;
    toy::ColliderComponent* mTargetCollider = nullptr;
    int                     mSelectedTarget = NO_TARGET;
    float                   mLockLostTime   = 0.0f;

    enum class PlayMode { Free, Locked, Retargeting };
    PlayMode mPlayMode = PlayMode::Free;
    float mHitStopRemaining = 0.0f;
    Vector3 mKnockbackOffset = Vector3::Zero;
    float mKnockbackDuration = 0.0f;
    float mKnockbackRemaining = 0.0f;

    int mAttackClip = -1;
    AttackTiming mAttackTiming {};
    Vector3 mAttackOrigin = Vector3::Zero;
    Vector3 mApproachOffset = Vector3::Zero;
    float mLastAttackProgress = 0.0f;
    bool  mAttackActiveEmitted = false;
    bool     mMovable  = true;

    Signal<PlayModeEvent> mOnPlayModeChanged;
    bool                  mWasLocked            = false;
    bool                  mPlayModeEventEmitted = false; // 初回は値に関わらず必ず1回通知する

    int mHp = 0;
    toy::TextBillboardComponent* mNameBoard = nullptr;
    Signal<DamageEvent> mOnDamaged;
    Signal<AttackHitEvent> mOnAttackHit;
    Signal<AttackReceivedEvent> mOnAttackReceived;
    Signal<AttackActiveEvent> mOnAttackActive;
    std::vector<toy::ColliderComponent*> mPreviousHitboxes;
    std::vector<toy::ColliderComponent*> mCurrentHitboxes;
};

} // namespace toy::kit
