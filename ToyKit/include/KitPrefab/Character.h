#pragma once

#include "KitPrefab/Prefab.h"
#include "KitBehavior/LockOnController.h"
#include "KitPrefab/CharacterDesc.h"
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
// Character
//  人間・動物・モンスターに共通の Prefab（設計方針 4）。
//  Player/NPC で Prefab を分けない（設計方針 4）ため、同じ Character を
//  プレイヤーにも NPC にも使う。
//
//  enablePlayerControl で移動とカメラを生成する。enableLockOnCombat は
//  従来どおり移動・カメラに加え、索敵・対象選択・解除も有効化する。
//
//  移動そのものの入力（スティック等）は内部の MoveComponent/CameraComponent が
//  自前で toy::InputState を受け取るため、Character 側で中継する必要はない。
//=============================================================================
class Character : public Prefab
{
public:
    Character(toy::Application* app, const CharacterDesc& desc);
    ~Character() override = default;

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
    TargetHandle GetDamageSource() const override { return GetTargetHandle(); }
    bool IsPlayerTeamBody() const;
    bool IsEnemyTeamBody() const;
    // HP を回復する（上限は maxHp）。HP 0 からも回復するため、
    // 撃破済みの相手を回復させてよいかは呼び出し側が判断する。
    void Heal(int amount);
    Signal<DamageEvent>& OnDamaged() { return mOnDamaged; }
    Signal<AttackHitEvent>& OnAttackHit() { return mOnAttackHit; }
    Signal<AttackReceivedEvent>& OnAttackReceived() { return mOnAttackReceived; }
    Signal<AttackActiveEvent>& OnAttackActive() { return mOnAttackActive; }
    bool IsDefeated() const override { return mDesc.maxHp > 0 && mHp <= 0; }

    // HP（CharacterDesc::maxHp が0のままなら常に0）
    int GetHp()    const { return mHp; }
    toy::Knockback GetAttackKnockback() const { return mDesc.knockback; }
    int GetMaxHp() const { return mDesc.maxHp; }

    // 近接攻撃用コライダーの有効/無効切り替え（攻撃モーション中だけ true にする想定）
    float MeleeReach(const toy::ColliderComponent* target) const;
    void PlayAttack(int clipIndex, int returnClipIndex, AttackTiming timing,
                    toy::AnimFlags flags = toy::AnimFlags::None,
                    const toy::ColliderComponent* target = nullptr);
    void CancelAttack();
    void SetAttackColliderActive(bool active);
    bool IsAttackColliderActive() const;

    // ロックオン戦闘（L1/R1/B 相当）
    // 現在のロックを優先し、未選択なら範囲内の候補を初回選択ルールで選ぶ。
    bool TryLockOnTarget();
    void SelectNextTarget();
    void SelectPrevTarget();
    void ReleaseTarget();

    bool IsTargetLocked() const { return GetLockedTarget() != nullptr; }
    bool HasLockedTarget() const { return IsTargetLocked(); }

    // 取得した本体 Collider はその場でのみ使用する。
    const toy::ColliderComponent* GetLockedTarget() const
    {
        return mLockOn ? mLockOn->LockedCollider() : nullptr;
    }

    // Free/Lockedモードが切り替わった事実の通知。これが「カメラ切換え」を
    // 意味することは Character は知らない——どのカメラを有効化するかの対応付けと
    // 実行（CameraManager::SetActiveCamera）は Game Logic 側の責務とする
    // （Player/NPC 共通の Character にカメラの知識を持たせすぎないため）。
    Signal<PlayModeEvent>& OnPlayModeChanged() { return mOnPlayModeChanged; }

    // Game Logic がカメラ切換えを判断する際に使う、Character 自身が所有する
    // カメラ Component へのアクセス（生成できるのは Actor を持つ Prefab 側だけ
    // のため、Component の所有自体は Character に残す）。
    toy::OrbitCameraComponent*  GetOrbitCamera()  const { return mOrbitCamera; }
    toy::FollowCameraComponent* GetFollowCamera() const { return mFollowCamera; }

protected:
    void OnUpdate(float deltaTime) override;

private:
    std::string GetNameBoardText() const;
    void SetupMesh(const CharacterDesc& desc);
    void SetupCollider(const CharacterDesc& desc);
    void SetupAttackCollider(const CharacterDesc& desc);
    void SetupGravity(const CharacterDesc& desc);
    void SetupMove();
    void SetupCamera(const CharacterDesc& desc);

    void ApplyDamage(int amount, const Vector3& hitDirection, TargetHandle attacker = {},
                     toy::Knockback knockback = {false});
    void UpdateKnockback(float deltaTime);
    void StopAttacking() override;
    bool MoveUntilWall(Vector3 step);
    void BeginAttackMovement(const toy::ColliderComponent* collider);
    void UpdateAttackMovement(float progress);
    void HandleCollision(const CollisionEvent& event);

    void UpdateMode();
    void UpdateMovableRecovery();

    CharacterDesc mDesc;

    toy::SkeletalMeshComponent* mMesh           = nullptr;
    toy::ColliderComponent*     mCollider       = nullptr;
    toy::ColliderComponent*     mAttackCollider = nullptr;
    toy::GravityComponent*      mGravity        = nullptr;

    toy::DirMoveComponent*   mDirMove    = nullptr;
    toy::OrbitMoveComponent* mOrbitMove  = nullptr;
    toy::MoveComponent*      mActiveMove = nullptr;

    toy::OrbitCameraComponent*  mOrbitCamera  = nullptr;
    toy::FollowCameraComponent* mFollowCamera = nullptr;


    std::optional<LockOnController> mLockOn;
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
