//=============================================================================
// PhysWorld_Collision.cpp
//  Collider 管理 / ペア走査 / 衝突コールバック
//=============================================================================
#include "Physics/PhysWorld.h"

#include "Physics/ColliderComponent.h"
#include "Physics/GravityComponent.h"
#include "Engine/Core/Actor.h"
#include "Movement/MoveComponent.h"

#include <algorithm>
#include <iostream>

namespace toy {

//=============================================================================
// 押し出しの優先度には、速度ではなく前回の記録からの位置差を使う。
// Actor::SetPosition による直接移動も対象にする。初回は比較できないため静止扱い。
//=============================================================================
void PhysWorld::UpdateMovementTracking()
{
    constexpr float kMoveEpsSq = 1e-6f;

    // 前フレームの判定結果をクリア（mLastActorPositions は履歴として残す）
    mIsMovingThisFrame.clear();

    for (auto* c : mRegistry.Items())
    {
        if (!c)
        {
            continue;
        }

        Actor* actor = c->GetOwner();
        if (!actor)
        {
            continue;
        }

        // 同じ Actor が複数 Collider を持つ場合は一度だけ判定する
        if (mIsMovingThisFrame.find(actor) != mIsMovingThisFrame.end())
        {
            continue;
        }

        const Vector3 pos = actor->GetPosition();

        bool moving = false;
        auto it = mLastActorPositions.find(actor);
        if (it != mLastActorPositions.end())
        {
            moving = (pos - it->second).LengthSq() > kMoveEpsSq;
        }

        mIsMovingThisFrame[actor] = moving;
        mLastActorPositions[actor] = pos;
    }
}

bool PhysWorld::IsActorMoving(const Actor* actor) const
{
    if (!actor)
    {
        return false;
    }

    auto it = mIsMovingThisFrame.find(actor);
    return it != mIsMovingThisFrame.end() && it->second;
}

//=============================================================================
// Collider 管理
//=============================================================================
ColliderComponent* ColliderHandle::Resolve() const
{
    const auto slot = mSlot.lock();
    return slot && slot->collider->GetEnabled() ? slot->collider : nullptr;
}

uint64_t ColliderHandle::Id() const
{
    const auto slot = mSlot.lock();
    return slot ? slot->id : 0;
}

void ColliderRegistry::Add(ColliderComponent* c)
{
    if (!c || Contains(c)) return;
    auto slot = std::make_shared<ColliderHandle::Slot>(ColliderHandle::Slot{c, mNextId++});
    mSlots.emplace(c, slot);
    c->mHandle = ColliderHandle(slot);
    mItems.push_back(c);
}

bool ColliderRegistry::Remove(ColliderComponent* c)
{
    if (!mSlots.erase(c)) return false;
    std::erase(mItems, c);
    return true;
}

void PhysWorld::AddCollider(ColliderComponent* c)
{
    mRegistry.Add(c);
}

void PhysWorld::RemoveCollider(ColliderComponent* c)
{
    if (!mRegistry.Remove(c)) return;
    Actor* owner = c->GetOwner();
    if (owner)
    {
        const bool stillReferenced = std::any_of(mRegistry.Items().begin(), mRegistry.Items().end(),
            [owner](const ColliderComponent* other) { return other && other->GetOwner() == owner; });

        if (!stillReferenced)
        {
            mLastActorPositions.erase(owner);
            mIsMovingThisFrame.erase(owner);
        }
    }
}

//=============================================================================
// フラグ検索ユーティリティ
//=============================================================================
void PhysWorld::GetCollidersByAnyFlags(uint32_t mask,
                                      std::vector<ColliderComponent*>& out) const
{
    for (auto* col : mRegistry.Items())
    {
        if (!col)
        {
            continue;
        }

        if (!col->GetEnabled())
        {
            continue;
        }

        if ((col->GetFlags() & mask) != 0)
        {
            out.push_back(col);
        }
    }
}

void PhysWorld::GetCollidersByAllFlags(uint32_t mask,
                                      std::vector<ColliderComponent*>& out) const
{
    for (auto* col : mRegistry.Items())
    {
        if (!col)
        {
            continue;
        }

        if (!col->GetEnabled())
        {
            continue;
        }

        if ((col->GetFlags() & mask) == mask)
        {
            out.push_back(col);
        }
    }
}

//=============================================================================
// Collider ペア走査 + コールバック + 押し戻し
//  ignoreCollider で指定した相手からの押し戻しを抑制する。
//  壁沿いの移動（allowY=false）では、接地中の床による水平方向の押し戻しだけを除外できる。
//=============================================================================
void PhysWorld::CollideAndCallback(uint32_t flagA,
                                   uint32_t flagB,
                                   bool doPushBack,
                                   bool allowY,
                                   bool stopVerticalSpeed)
{
    constexpr float kMinPushSq = 1e-10f;

    for (auto* c1 : mRegistry.Items())
    {
        if (!c1 || !c1->GetEnabled())
        {
            continue;
        }
        if (!c1->HasAnyFlag(flagA))
        {
            continue;
        }

        Actor* ownerA = c1->GetOwner();
        if (!ownerA)
        {
            continue;
        }

        bool    collided  = false;
        Vector3 bestPush  = Vector3::Zero;
        float   bestLenSq = 0.0f;
        bool    hasPush   = false;

        for (auto* c2 : mRegistry.Items())
        {
            if (!c2 || !c2->GetEnabled())
            {
                continue;
            }
            if (!c2->HasAnyFlag(flagB))
            {
                continue;
            }

            Actor* ownerB = c2->GetOwner();
            if (!ownerB)
            {
                continue;
            }
            if (ownerA == ownerB)
            {
                continue;
            }

            if (!(JudgeWithRadius(c1, c2) && JudgeWithOBB(c1, c2)))
            {
                continue;
            }

            // 通知
            c1->Collided(c2);
            c2->Collided(c1);
            collided = true;

            if (!doPushBack)
            {
                continue;
            }
            if (c1->IsTrigger() || c2->IsTrigger())
            {
                continue;
            }

            // 静止側(ownerA)へ移動中の相手(ownerB)がぶつかってきた場合は、
            // 静止側を動かさない。押し出しは ownerB 側のパス
            // (ownerB が flagA として処理される側)に任せる。
            if (!IsActorMoving(ownerA) && IsActorMoving(ownerB))
            {
                continue;
            }

            Vector3 push = ComputePushBackDirection(c1, c2, allowY);
            if (!allowY)
            {
                push.y = 0.0f;
            }

            const float lenSq = push.LengthSq();
            if (lenSq <= kMinPushSq)
            {
                continue;
            }

            if (!hasPush || lenSq > bestLenSq)
            {
                bestLenSq = lenSq;
                bestPush  = push;
                hasPush   = true;
            }
        }

        if (collided && hasPush)
        {
            ownerA->SetPosition(ownerA->GetPosition() + bestPush);

            if (stopVerticalSpeed)
            {
                if (auto* move = ownerA->GetComponent<MoveComponent>())
                {
                    move->SetVerticalSpeed(0.0f);
                }
            }
        }
    }
}

//=============================================================================
// PhysWorld 全体テスト（1フレーム分）
//=============================================================================
void PhysWorld::Test()
{
    // 押し出し優先度判定用: 前フレームからの移動量を更新
    UpdateMovementTracking();

    // 前フレームの衝突情報をクリア
    for (auto* c : mRegistry.Items())
    {
        if (c)
        {
            c->ClearContacts();
        }
    }

    // 移動体 vs 壁
    CollideAndCallback(C_PLAYER_TEAM, C_WALL, true, false);
    CollideAndCallback(C_ENEMY_TEAM,  C_WALL, true, false);

    // キャラ同士
    CollideAndCallback(C_PLAYER_TEAM, C_ENEMY_TEAM);

    //============================================================
    // Combat: HITBOX -> HURTBOX
    //============================================================
    auto HasAll = [](const ColliderComponent* c, uint32_t mask)
    {
        if (!c)
        {
            return false;
        }
        if (!c->GetEnabled())
        {
            return false;
        }
        return ((c->GetFlags() & mask) == mask);
    };

    const uint32_t atkMask = C_PLAYER_TEAM | C_HITBOX;
    const uint32_t defMask = C_ENEMY_TEAM  | C_HURTBOX;

    for (auto* c1 : mRegistry.Items())
    {
        if (!HasAll(c1, atkMask))
        {
            continue;
        }

        for (auto* c2 : mRegistry.Items())
        {
            if (!HasAll(c2, defMask))
            {
                continue;
            }

            if (c1->GetOwner() == c2->GetOwner())
            {
                continue;
            }

            if (JudgeWithRadius(c1, c2) && JudgeWithOBB(c1, c2))
            {
                c1->Collided(c2);
                c2->Collided(c1);
            }
        }
    }
}

} // namespace toy
