#include "KitPrefab/Prefab.h"

#include "Engine/Core/Actor.h"
#include "Engine/Developer/DebugMonitor.h"
#include "Engine/Developer/SensorGuide.h"
#include "Graphics/Mesh/WireframeComponent.h"
#include "Engine/Core/Application.h"
#include "Engine/Runtime/AnimationPlayer.h"
#include "Graphics/Mesh/SkeletalMeshComponent.h"
#include "Asset/AssetManager.h"
#include "Physics/ColliderComponent.h"
#include "Physics/GravityComponent.h"
#include "Audio/SoundComponent.h"
#include "Physics/PhysWorld.h"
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

// 描画時に F5 の状態を確認するので、ポーズ中も切り替えられる。
class SensorLines final : public toy::WireframeComponent
{
public:
    SensorLines(toy::Actor* actor, const toy::SensorComponent::Desc& desc, bool nearRange)
        : WireframeComponent(actor, 9999), mDesc(desc), mNearRange(nearRange)
    {
        SetColor(nearRange ? Vector3(1.f, .816f, .365f) : Vector3(.447f, .949f, .6f));
        SetDepthWrite(false);
    }

    void GatherRenderItems(toy::RenderQueue& queue) override
    {
        const auto* monitor = GetOwner()->GetApp()->GetDebugMonitor();
        if (!monitor || !monitor->AreDebugLinesVisible()) return;
        const auto* body = static_cast<PrefabActorAdapter*>(GetOwner())->GetPrefab();
        if (!body || !body->IsActive() || body->IsDefeated()) return;

        // 検知距離はワールド単位。配置時のスケールを打ち消し、位置と回転だけ追従する。
        const float scale = GetOwner()->GetScale();
        if (scale <= 0) return;
        if (scale != mScale)
        {
            std::vector<Vector3> points;
            toy::DrawSensorGuide(mDesc.fovRad, mDesc.maxDist / scale, mDesc.nearOverrideDist / scale, false,
                [&](const Vector3& a, const Vector3& b, bool nearRange)
                {
                    if (nearRange != mNearRange) return;
                    points.push_back(a);
                    points.push_back(b);
                });
            SetLines(points);
            mScale = scale;
        }
        WireframeComponent::GatherRenderItems(queue);
    }

private:
    toy::SensorComponent::Desc mDesc;
    bool mNearRange;
    float mScale = 0;
};

} // namespace detail

void Prefab::EnableSensorDebugLines()
{
    if (!mSensor || !mApp->IsDeveloperMode() || mActor->GetComponent<detail::SensorLines>()) return;
    const auto& desc = mSensor->GetDesc();
    mActor->CreateComponent<detail::SensorLines>(desc, false);
    if (desc.nearOverrideDist > 0)
        mActor->CreateComponent<detail::SensorLines>(desc, true);
}

Prefab* Prefab::FromActor(toy::Actor* actor)
{
    auto* adapter = dynamic_cast<detail::PrefabActorAdapter*>(actor);
    return adapter ? adapter->GetPrefab() : nullptr;
}

Prefab::Prefab(toy::Application* app)
    : mApp(app)
{
    static uint64_t nextInstanceId = 1;
    mTargetSlot = std::make_shared<TargetHandle::Slot>(this, nextInstanceId++);
    mActor = mApp->GetActorManager()->Create<detail::PrefabActorAdapter>(this);
}

Prefab::~Prefab()
{
    mTargetSlot.reset();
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

void Prefab::SetupFootstep(const std::string& path, float volume)
{
    if (path.empty() || volume <= 0.0f) return;

    mFootstepSound = GetActor()->CreateComponent<toy::SoundComponent>();
    mFootstepSound->SetSound(path);
    mFootstepSound->SetVolume(volume);
    mFootstepSound->Enable3DSound(true);
}

void Prefab::UpdateFootstepSound(bool movable)
{
    if (!mFootstepSound) return;

    // NPC は MoveComponent を使わずに座標を更新する。旋回と上下移動は除く。
    const auto& pos = GetPosition();
    const float dx = pos.x - mFootstepPosition.x;
    const float dz = pos.z - mFootstepPosition.z;
    const bool moving = mHasFootstepPosition && dx * dx + dz * dz > 1e-8f;
    mFootstepPosition = pos;
    mHasFootstepPosition = true;

    if (moving && movable && IsActive() && !IsDefeated() && (!mGravity || mGravity->IsGrounded()))
    {
        if (!mFootstepSound->IsPlaying()) mFootstepSound->Play();
    }
    else if (mFootstepSound->IsPlaying())
    {
        mFootstepSound->Stop();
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
    return body ? body->mTargetSlot->id : 0;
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

void Prefab::BeginDying(bool despawnOnDeath)
{
    if (!IsActive()) return;
    mDespawnOnDeath = despawnOnDeath;
    mLifecycleState = LifecycleState::Dying;
    mLifecycleTime = 0.0f;
    StopAttacking();
    ClearTargetMarker();
}

void Prefab::Despawn()
{
    if (IsDespawned() || mLifecycleState == LifecycleState::Despawning) return;
    // 倒れたまま保持していた個体も、明示的な退場時はフェードと回収を進める。
    if (mLifecycleState == LifecycleState::Downed) mActor->SetState(toy::Actor::State::Active);
    mLifecycleState = LifecycleState::Despawning;
    mLifecycleTime = 0.0f;
    StopAttacking();
    ClearTargetMarker();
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
        if (!mDespawnOnDeath)
        {
            // 最終姿勢と個体を残し、退場通知や再出現は発生させない。
            mLifecycleState = LifecycleState::Downed;
            if (mLifecycleBoard) mLifecycleBoard->SetVisible(false);
            SetCollisionEnabled(false);
            mActor->SetState(toy::Actor::State::Paused);
            break;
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
        // 退場後の次の Scene 更新で所有者が回収できるようにする。
        mCanCollect = true;
        // シーンが所有を続ける味方も、退場後はセンサーや重力を更新しない。
        mActor->SetState(toy::Actor::State::Paused);
        return;
    }
    if (IsActive()) DetectCollisionEvents();
    if (IsDespawned()) return;
    DetectGroundedEvent();
    UpdateNameBoard();
    if (IsDefeated()) ClearTargetMarker();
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
    mNameActor = mApp->GetActorManager()->Create<toy::Actor>();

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
        mCandidateSprite = CreateTargetSprite(candidateTex);
    }
    if (!lockedTex.empty())
    {
        mLockedSprite = CreateTargetSprite(lockedTex);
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

void Prefab::SetTargetMarker(const Prefab& observer, TargetMarker marker)
{
    if (marker == TargetMarker::None)
    {
        if (mMarkerOwner.Resolve() == &observer) ClearTargetMarker();
        return;
    }
    if (!IsActive() || IsDefeated()) return;
    if (mMarkerOwner.Resolve() != &observer) mMarkerOwner = observer.GetTargetHandle();
    if (mTargetMarker == marker) return;
    mTargetMarker = marker;
    UpdateTargetSprites();
}

void Prefab::ClearTargetMarker()
{
    if (mTargetMarker == TargetMarker::None) return;
    mMarkerOwner = {};
    mTargetMarker = TargetMarker::None;
    UpdateTargetSprites();
}

void Prefab::UpdateTargetSprites()
{
    if (mCandidateSprite) mCandidateSprite->SetVisible(mTargetMarker == TargetMarker::Candidate);
    if (mLockedSprite) mLockedSprite->SetVisible(mTargetMarker == TargetMarker::Locked);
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
void Prefab::SetupSensor(float fovDeg, float maxDist, toy::ViewFilter filter, bool requireLOS, float nearDist)
{
    if (mSensor) return;
    toy::SensorComponent::Desc desc;
    desc.fovRad     = Math::ToRadians(fovDeg);
    desc.maxDist    = maxDist;
    desc.filter     = filter;
    desc.requireLOS = requireLOS;
    desc.nearOverrideDist = nearDist;
    desc.nearOverrideRequireLOS = requireLOS;

    mSensor = mActor->CreateComponent<toy::SensorComponent>(desc);
}

bool Prefab::HasSensorHit() const
{
    const auto* world = mApp->GetPhysWorld();
    for (const auto& hit : GetSensorHits())
        if (world->ResolveViewHit(hit)) return true;
    return false;
}

bool Prefab::CanSee(const Prefab& target) const
{
    for (const auto& hit : GetSensorHits())
    {
        const auto* col = mApp->GetPhysWorld()->ResolveViewHit(hit);
        if (col && col->GetOwner() == target.mActor) return true;
    }
    return false;
}

std::span<const toy::ViewQueryHit> Prefab::GetSensorHits() const
{
    if (!mSensor || IsDespawned()) return {};
    return mSensor->GetHits();
}

} // namespace toy::kit
