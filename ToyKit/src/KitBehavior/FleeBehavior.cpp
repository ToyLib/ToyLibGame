#include "KitBehavior/FleeBehavior.h"
#include "KitPrefab/Prefab.h"
#include "KitBehavior/MovementUtil.h"

#include <algorithm>
#include <cstdlib>

namespace toy::kit {

namespace {
float RandomDuration(float minimum, float maximum)
{
    const float upper = std::max(0.0f, maximum);
    const float lower = std::clamp(minimum, 0.0f, upper);
    const float fraction = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
    return lower + (upper - lower) * fraction;
}
} // namespace

//-----------------------------------------------------------------------------
void FleeBehavior::OnStart(Prefab& body)
{
    mBody = &body;

    // Idle : body の視界センサー（HasSensorHit）に捉えたら Flee へ。
    //        入った瞬間、ターゲットの方を向く（見失って落ち着く動作）。
    // Flee : ターゲットと反対方向を向いて、その方向へ前進する（振り返って走って
    //        逃げる）。loseDistance より離れたら Idle へ戻る（Flee 中は背を向けて
    //        いるため、前方視野の Sensor では見失い判定ができない——距離のみで
    //        判定する。クラスコメント参照）。
    // stopRange 内では Idle に戻り、ターゲットが離れるまで逃走を再開しない。
    mFSM.Register(State::Idle,
        /* onUpdate */ [this](float)
        {
            if (HasTarget() && mBody->HasSensorHit() && !IsTargetTooClose())
            {
                mFSM.To(State::Flee);
            }
        },
        /* onEnter */ [this]
        {
            mBody->PlayAnimationBlend(mDesc.idleAnim, mDesc.animBlendSec);

            if (HasTarget())
            {
                const Vector3 dir = DirectionTowardPointXZ(*mBody, mTarget->GetPosition());
                FaceDirectionXZ(*mBody, dir);
            }
        }
    );

    mFSM.Register(State::Flee,
        /* onUpdate */ [this](float dt)
        {
            if (!HasTarget() || IsTargetTooClose())
            {
                mFSM.To(State::Idle);
                return;
            }

            const Vector3 dir = DirectionAwayFromPointXZ(*mBody, mTarget->GetPosition());
            FaceDirectionXZ(*mBody, dir);
            MoveInDirectionXZ(*mBody, dir, mDesc.moveSpeed, dt);

            if (GetDistanceXZ(*mBody, mTarget->GetPosition()) > mDesc.loseDistance)
            {
                mFSM.To(State::Idle);
            }
            else if (mDesc.fleeDurationMax > 0.0f && mFSM.GetTimer() >= mStateDuration)
            {
                mFSM.To(State::Observe);
            }
        },
        /* onEnter */ [this]
        {
            mBody->PlayAnimationBlend(mDesc.fleeAnim, mDesc.animBlendSec);
            if (mDesc.fleeDurationMax > 0.0f)
            {
                mStateDuration = RandomDuration(mDesc.fleeDurationMin, mDesc.fleeDurationMax);
            }
        }
    );

    // Idle にすぐ戻すと視界内の相手を再検知するため、再接近まで Observe を維持する。
    mFSM.Register(State::Observe,
        /* onUpdate */ [this](float)
        {
            if (!HasTarget())
            {
                mFSM.To(State::Idle);
                return;
            }

            const float distance = GetDistanceXZ(*mBody, mTarget->GetPosition());
            if (distance > mDesc.loseDistance)
            {
                mFSM.To(State::Idle);
                return;
            }

            FaceTowardPointXZ(*mBody, mTarget->GetPosition());
            if (mFSM.GetTimer() >= mStateDuration && distance <= mDesc.resumeFleeDistance
                && !IsTargetTooClose())
            {
                mFSM.To(State::Flee);
            }
        },
        /* onEnter */ [this]
        {
            mBody->PlayAnimationBlend(mDesc.idleAnim, mDesc.animBlendSec);
            mStateDuration = RandomDuration(mDesc.observeDurationMin, mDesc.observeDurationMax);
        }
    );

    mFSM.Start(State::Idle);
}

bool FleeBehavior::IsTargetTooClose() const
{
    return mDesc.stopRange > 0.0f
        && GetDistanceXZ(*mBody, mTarget->GetPosition()) <= mDesc.stopRange;
}

//-----------------------------------------------------------------------------
void FleeBehavior::OnUpdate(Prefab& /*body*/, float deltaTime)
{
    mFSM.Update(deltaTime);
}

} // namespace toy::kit
