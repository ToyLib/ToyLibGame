#pragma once

#include "KitBehavior/CompositeBehavior.h"
#include "CombatBehaviorDesc.h"

#include <vector>

namespace toy::kit::character {

// 通常時と戦闘中で一つの状態機械を共有する。前半の状態は Routines.cpp、
// Chase 以降は CombatBehavior.cpp で登録する。
// Observe は逃走後に再逃走・帰還を判断し、CombatObserve は離脱後に再接近の仕方を選ぶ。
// 同じ ObserveAction を使っても次の行動が異なるため、状態を分けている。
enum class CombatState
{
    Idle, Wander, Alert, Flee, Observe, Return,
    Chase, Attack, Retreat, CombatObserve, Strafe
};

// 攻撃後の動きとして有効にする部品。
struct AfterAttack
{
    bool retreat { true }; // 離脱して様子を見る
    bool strafe  { true };  // 相手を中心に横移動する
};

//=============================================================================
// CombatBehavior
//  敵と仲間が共有する戦闘 AI。平常時の行動と戦闘を同じ状態機械で更新する。
//  発見時は平常状態からの遷移、被弾時は OnDamaged の通知をきっかけに追跡を始める。
//  Chase 以降の戦闘ルールは、どちらの経路でも共通。
//=============================================================================
class CombatBehavior : public toy::kit::CompositeBehavior<CombatState>
{
public:
    // disengage は戦闘終了時の戻り先。生成側で登録する Idle または Return を渡す。
    // 攻撃直後に選べる行動は after で指定する。
    CombatBehavior(const CombatBehaviorDesc& desc, CombatState disengage, AfterAttack after = {});
    // 生成時に指定する。視界外から被弾し、対象がいないときの反撃先は player。
    void EnablePlayerTeamTargeting(Prefab* player);
    void OnStart(toy::kit::Prefab& body) override;
    void OnUpdate(Prefab& body, float deltaTime) override;

protected:
    void EnableEnemyTeamTargeting() { mTargetTeam = TargetTeam::Enemy; }
    void UpdateCombat(Prefab& body, float deltaTime, bool allowTargeting);

private:
    TargetingDesc mTargeting;
    enum class TargetTeam { Fixed, Player, Enemy };
    TargetTeam mTargetTeam { TargetTeam::Fixed };
    CombatTrigger mTrigger;
    bool mRetaliationPending { false };
    TargetHandle mLastAttacker;
    float mSwitchCooldown { 0.0f };
    float mDisengageDistance;
    TargetHandle mPlayer;
};

// from の各状態から、視界に相手を捉えたら追跡に入る遷移を登録する。
// 同じ状態の他の遷移より優先するため、普段の行動を登録する前に呼ぶ。
void AddSightTrigger(CombatBehavior& ai, const std::vector<CombatState>& from, float range);

// 平常行動と戦闘遷移を組み立てる。対象は生成後に設定する。
std::unique_ptr<CombatBehavior> BuildCombatBehavior(const CombatBehaviorDesc& desc);

TargetHandle SelectPlayerTeamTarget(const Prefab& observer, TargetHandle current = {},
                                    TargetPolicy policy = TargetPolicy::Nearest);

} // namespace toy::kit::character
