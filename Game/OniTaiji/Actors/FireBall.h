#pragma once

#include "ToyKit.h"

#include <memory>

namespace onitaiji {

//=============================================================================
// FireBall
//  プレイヤーの飛び道具。当たり判定付きの Projectile Prefab を内包する使い切りの
//  Game Logic クラス。その場で少しタメてから飛び、ロックした相手へゆるく追尾する。
//  命中するか壁に当たると小さく爆発し、その場でしばらく燃えて終わる（当たらなければ寿命切れで終わる）。
//  回収と破棄は持ち主が IsFinished() を見て行う。
//=============================================================================
class FireBall
{
public:
    // homingTarget は同一性の比較にだけ使い、中身は参照しない。
    FireBall(toy::Application* app, const Vector3& position, const Vector3& direction,
             const toy::ColliderComponent* homingTarget);

    // lockedTarget: 持ち主が今ロックしている相手（無ければ nullptr）。
    // 発射時の相手と同じ間だけ追尾する。
    // キャラに命中したことを検出したフレームだけ true を返す。
    bool Update(float deltaTime, const toy::ColliderComponent* lockedTarget);

    bool IsFinished() const;

private:
    void Explode();

    toy::Application*             mApp = nullptr;
    toy::kit::Projectile          mBody;
    std::unique_ptr<toy::kit::Projectile> mExplosion; // 命中した瞬間の爆発
    Vector3                       mDirection;
    const toy::ColliderComponent* mHomingTarget = nullptr;

    float mChargeRemaining = 0.0f; // 発射までのタメ
    float mBurnRemaining   = 0.0f; // 命中後に燃え続ける時間
    bool  mBurning         = false;
};

} // namespace onitaiji
