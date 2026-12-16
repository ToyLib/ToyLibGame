#pragma once

#include "KitBehavior/IBehavior.h"
#include "KitCharacter/Control/PlayerControlDesc.h"

namespace toy::kit { class Character; }

namespace toy::kit::character {

// CreatePlayer 専用。技を追加する場合は TryAction、操作全体を変える場合は OnInput を上書きする。
class StandardPlayerBehavior : public IBehavior
{
public:
    StandardPlayerBehavior(const PlayerMotions& motions, bool canAttack)
        : mMotions(motions), mCanAttack(canAttack) {}

    void OnStart(Prefab& prefab) final;
    void OnInput(Prefab& prefab, const InputState& input) override;

protected:
    virtual void OnPlayerStart() {}
    virtual void OnHit();
    virtual void OnDefeated();
    // 地上で操作可能なときに呼ばれる。true を返すと移動モーションを再生しない。
    virtual bool TryAction(const InputState& input);

    Character* mBody = nullptr;
    PlayerMotions mMotions;

private:
    bool mCanAttack;
};

} // namespace toy::kit::character
