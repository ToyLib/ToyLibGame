#include "KitPrefab/Prefab.h"

#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Engine/Runtime/AnimationPlayer.h"
#include "Graphics/Mesh/SkeletalMeshComponent.h"
#include "Asset/AssetManager.h"
#include "Physics/ColliderComponent.h"
#include "Physics/GravityComponent.h"
#include "Physics/SensorComponent.h"
#include "Graphics/Sprite/GroundConformSpriteComponent.h"
#include "Graphics/Billboard/TextBillboardComponent.h"
#include "Audio/SoundComponent.h"

namespace toy::kit {

namespace detail {

//=============================================================================
// PrefabActorAdapter
//  Prefab を toy::Actor の更新ループに接続するための内部実装専用アダプタ。
//  ゲーム側・Prefab派生クラスの外からは見えない（Prefab.cpp 内に閉じる）。
//=============================================================================
class PrefabActorAdapter : public toy::Actor
{
public:
    PrefabActorAdapter(toy::Application* app, Prefab* owner)
        : toy::Actor(app)
        , mOwner(owner)
    {}

    void UpdateActor(float deltaTime) override
    {
        if (mOwner) mOwner->TickFromActor(deltaTime);
    }

    // Prefab が破棄されるときに呼ぶ。
    // Actor 自体は Dead マーク後も同フレーム中に Update() され得るため、
    // 参照先が既に破棄されたあとの UpdateActor() 呼び出しに備えて
    // 逆参照を確実に断つ。
    void ClearOwner() { mOwner = nullptr; }
    Prefab* GetPrefab() const { return mOwner; }

private:
    Prefab* mOwner = nullptr;
};

} // namespace detail

Prefab* Prefab::FromActor(toy::Actor* actor)
{
    auto* adapter = dynamic_cast<detail::PrefabActorAdapter*>(actor);
    return adapter ? adapter->GetPrefab() : nullptr;
}

Prefab::Prefab(toy::Application* app)
    : mApp(app)
{
    static uint64_t nextInstanceId = 1;
    mInstanceId = nextInstanceId++;
    mActor = mApp->CreateActor<detail::PrefabActorAdapter>(this);
}

Prefab::~Prefab()
{
    if (mNameActor)
    {
        mNameActor->SetState(toy::Actor::State::Dead);
    }

    if (mActor)
    {
        // Actor 側からの逆参照を先に断ってから Dead マークする
        static_cast<detail::PrefabActorAdapter*>(mActor)->ClearOwner();
        mActor->DestroyActor();
    }
}

void Prefab::SetPosition(const Vector3& pos)
{
    mActor->SetPosition(pos);
}

void Prefab::SetPositionBoundsXZ(const Vector3& min, const Vector3& max)
{
    mActor->SetPositionBoundsXZ(min, max);
}

const Vector3& Prefab::GetPosition() const
{
    return mActor->GetPosition();
}

void Prefab::SetRotation(const Quaternion& rot)
{
    mActor->SetRotation(rot);
}

const Quaternion& Prefab::GetRotation() const
{
    return mActor->GetRotation();
}

const Matrix4& Prefab::GetWorldTransform() const
{
    return mActor->GetWorldTransform();
}

Vector3 Prefab::GetForward() const
{
    return mActor->GetForward();
}

void Prefab::SetScale(float scale)
{
    mActor->SetScale(scale);
}

float Prefab::GetScale() const
{
    return mActor->GetScale();
}

uint64_t Prefab::TargetId(const toy::ColliderComponent* collider)
{
    auto* body = collider ? FromActor(collider->GetOwner()) : nullptr;
    return body ? body->mInstanceId : 0;
}

void Prefab::Spawn(const LifecycleDesc& desc)
{
    if (mSpawnCalled || !IsActive()) return;
    mSpawnCalled = true;
    mLifecycle = desc;
    mLifecycleState = LifecycleState::Spawning;
    if (!mLifecycleMesh || desc.spawnFadeSec <= 0.0f)
    {
        FinishSpawn();
        return;
    }
    mLifecycleMesh->SetOpacity(0.0f);
    if (mLifecycleBoard) mLifecycleBoard->SetVisible(false);
}

void Prefab::FinishSpawn()
{
    mLifecycleState = LifecycleState::Active;
    if (mLifecycleMesh) mLifecycleMesh->SetOpacity(1.0f);
    if (mLifecycleBoard) mLifecycleBoard->SetVisible(true);
    mOnSpawned.Emit({*this});
}

void Prefab::BeginDying()
{
    if (!IsActive()) return;
    mLifecycleState = LifecycleState::Dying;
    mLifecycleTime = 0.0f;
    StopAttacking();
    UpdateTargetSprites();
}

void Prefab::Despawn()
{
    if (IsDespawned() || mLifecycleState == LifecycleState::Despawning) return;
    mLifecycleState = LifecycleState::Despawning;
    mLifecycleTime = 0.0f;
    StopAttacking();
    UpdateTargetSprites();
    if (mLifecycleBoard) mLifecycleBoard->SetVisible(false);
    // 出現途中で退場しても、不透明度を 1 に戻さない。
    mFadeStartOpacity = mLifecycleMesh ? mLifecycleMesh->GetOpacity() : 0.0f;
    mOnDespawnStarted.Emit({*this});
    if (mFadeStartOpacity <= 0.0f || mLifecycle.despawnFadeSec <= 0.0f) FinishDespawn();
}

void Prefab::FinishDespawn()
{
    mLifecycleState = LifecycleState::Despawned;
    if (mLifecycleMesh) mLifecycleMesh->SetOpacity(0.0f);
    SetVisible(false);
    SetCollisionEnabled(false);
    mOnDespawned.Emit({*this});
}

void Prefab::UpdateLifecycle(float deltaTime)
{
    switch (mLifecycleState)
    {
    case LifecycleState::Spawning:
        mLifecycleTime += deltaTime;
        if (mLifecycleTime >= mLifecycle.spawnFadeSec) FinishSpawn();
        else mLifecycleMesh->SetOpacity(mLifecycleTime / mLifecycle.spawnFadeSec);
        break;
    case LifecycleState::Dying:
        if (auto* anim = mLifecycleMesh ? mLifecycleMesh->GetAnimPlayer() : nullptr)
        {
            if (!anim->IsLooping() && !anim->IsFinished()) return;
        }
        mLifecycleTime += deltaTime;
        if (mLifecycleTime >= mLifecycle.despawnDelaySec) Despawn();
        break;
    case LifecycleState::Despawning:
        mLifecycleTime += deltaTime;
        if (mLifecycleTime >= mLifecycle.despawnFadeSec) FinishDespawn();
        else mLifecycleMesh->SetOpacity(mFadeStartOpacity * (1.0f - mLifecycleTime / mLifecycle.despawnFadeSec));
        break;
    default:
        break;
    }
}

void Prefab::TickFromActor(float deltaTime)
{
    if (IsDespawned())
    {
        // 無効化した Collider をセンサーの前回リストから外す更新を挟み、
        // 次の Scene 更新で初めて所有者が回収できるようにする。
        mCanCollect = true;
        return;
    }
    if (IsActive()) DetectCollisionEvents();
    if (IsDespawned()) return;
    DetectGroundedEvent();
    UpdateNameBoard();
    UpdateTargetSprites();
    OnUpdate(deltaTime);
    UpdateLifecycle(deltaTime);
}

void Prefab::DetectCollisionEvents()
{
    if (!mCollider) return;

    for (auto* other : mCollider->GetTargetColliders())
    {
        mOnCollision.Emit(CollisionEvent{ other });
        if (!IsActive()) break;
    }
}

void Prefab::DetectGroundedEvent()
{
    if (!mGravity) return;

    const bool grounded = mGravity->IsGrounded();
    if (grounded != mWasGrounded)
    {
        mWasGrounded = grounded;
        mOnGrounded.Emit(GroundedEvent{ grounded });
    }
}

//=============================================================================
// 名前ビルボード
//=============================================================================
toy::TextBillboardComponent* Prefab::SetupNameBoard(const std::string& name, const std::string& fontPath,
                                                   int fontSize, float yOffset, const Vector3& color)
{
    mNameYOffset = yOffset;

    // ビルボードを本体の Actor に持たせるとスケールの影響を受けるため、
    // 独立した Actor に持たせる
    mNameActor = mApp->CreateActor<toy::Actor>();

    auto* board = mNameActor->CreateComponent<toy::TextBillboardComponent>(101);
    auto  font  = mApp->GetAssetManager()->GetFont(fontPath, fontSize);
    mLifecycleBoard = board;
    board->SetFont(font);
    board->SetText(name);
    board->SetScale(0.01f);
    board->SetColor(color);
    return board;
}

void Prefab::UpdateNameBoard()
{
    if (!mNameActor) return;

    const Vector3& pos = GetPosition();
    mNameActor->SetPosition(Vector3(pos.x, pos.y + mNameYOffset, pos.z));
}

//=============================================================================
// ターゲット表示スプライト
//=============================================================================
void Prefab::SetupTargetSprites(const std::string& candidateTex, const std::string& lockedTex)
{
    if (!candidateTex.empty())
    {
        mCandidateSigne = CreateTargetSprite(candidateTex);
    }
    if (!lockedTex.empty())
    {
        mLockedSigne = CreateTargetSprite(lockedTex);
    }
}

toy::GroundConformSpriteComponent* Prefab::CreateTargetSprite(const std::string& texPath)
{
    auto* sprite = mActor->CreateComponent<toy::GroundConformSpriteComponent>();
    sprite->SetTexture(mApp->GetAssetManager()->GetTexture(texPath));
    sprite->SetSize(5, 5);
    sprite->SetBlendAdd(false);
    sprite->SetAlpha(1.0f);
    sprite->SetGroundLift(0.2f);
    sprite->SetGridDiv(4);
    sprite->SetMaxDeltaFromCenter(0.6f);
    sprite->SetVisible(false);
    return sprite;
}

void Prefab::UpdateTargetSprites()
{
    if (!mCollider) return;

    // センサーが倒れた相手を再検出しても、候補・ロックのマークは表示しない。
    const auto state = !IsActive() || IsDefeated() ? toy::TargetState::None : mCollider->GetTargetState();

    if (mCandidateSigne)
    {
        mCandidateSigne->SetVisible(state == toy::TargetState::Candidate);
    }
    if (mLockedSigne)
    {
        mLockedSigne->SetVisible(state == toy::TargetState::Locked);
    }
}

//=============================================================================
// アンビエントサウンド / 常時表示テキスト
//=============================================================================
void Prefab::SetupAmbientSound(const std::string& soundPath, float volume, bool loop)
{
    if (soundPath.empty()) return;

    auto* sound = mActor->CreateComponent<toy::SoundComponent>();
    sound->SetSound(soundPath);
    sound->SetVolume(volume);
    sound->SetLoop(loop);
    sound->Enable3DSound(true);
    sound->Play();
}

void Prefab::SetupSpeechText(const std::string& text, const std::string& fontPath,
                              int fontSize, const Vector3& color)
{
    if (text.empty()) return;

    auto* board = mActor->CreateComponent<toy::TextBillboardComponent>(500);
    board->SetFont(mApp->GetAssetManager()->GetFont(fontPath, fontSize));
    board->SetColor(color);
    board->SetText(text);
    board->SetScale(0.01f);
}

//=============================================================================
// 視界センサー
//=============================================================================
void Prefab::SetupSensor(float fovDeg, float maxDist, uint32_t targetMask, bool requireLOS)
{
    toy::SensorComponent::Desc desc;
    desc.fovRad     = Math::ToRadians(fovDeg);
    desc.maxDist    = maxDist;
    desc.targetMask = targetMask;
    desc.requireLOS = requireLOS;

    mSensor = mActor->CreateComponent<toy::SensorComponent>(desc);
}

bool Prefab::HasSensorHit() const
{
    return mSensor && !mSensor->GetHits().empty();
}

} // namespace toy::kit
