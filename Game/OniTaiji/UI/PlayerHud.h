#pragma once

#include "ToyKit.h"
#include "ToyLib.h"

namespace onitaiji {

//=============================================================================
// PlayerHud
//  画面右下に出すプレイヤーの HP / MP / 魔法の待ち時間ゲージ。値は持たず、持ち主が渡した値を
//  表示するだけ。表示用の Actor は自分で生成し、破棄時に片付ける。
//=============================================================================
class PlayerHud
{
public:
    PlayerHud(toy::Application* app, toy::kit::HudBindings& hud);
    ~PlayerHud();

    PlayerHud(const PlayerHud&)            = delete;
    PlayerHud& operator=(const PlayerHud&) = delete;

    void SetValues(int hp, int maxHp, int mp, int maxMp);

    // ratio: 次の魔法が使えるまでの進み具合（0〜1、1で使用可能）
    void SetMagicProgress(float ratio);

private:
    toy::Actor* mActor;
    toy::kit::HudGauge* mHp;
    toy::kit::HudGauge* mMp;
    toy::kit::HudGauge* mMagic;
};

} // namespace onitaiji
