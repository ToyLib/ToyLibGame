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
    explicit PlayerHud(toy::Application* app);
    ~PlayerHud();

    PlayerHud(const PlayerHud&)            = delete;
    PlayerHud& operator=(const PlayerHud&) = delete;

    void SetValues(int hp, int maxHp, int mp, int maxMp);

    // ratio: 次の魔法が使えるまでの進み具合（0〜1、1で使用可能）
    void SetMagicProgress(float ratio);

private:
    struct Gauge
    {
        toy::SpriteComponent*     fill  = nullptr;
        toy::TextSpriteComponent* value = nullptr;
        int shownValue = -1; // 文字テクスチャは値が変わったときだけ作り直す
        int shownMax   = -1;
    };

    toy::SpriteComponent* CreateRect(int drawOrder, float x, float y, float width, float height,
                                     const Vector3& color, float alpha);
    toy::TextSpriteComponent* CreateText(float x, float y, const std::string& text);
    Gauge CreateGauge(float y, const std::string& label, const Vector3& color);
    static void UpdateGauge(Gauge& gauge, int value, int max);

    toy::Application* mApp   = nullptr;
    toy::Actor*       mActor = nullptr;
    Gauge mHp;
    Gauge mMp;
    Gauge mMagic;
};

} // namespace onitaiji
