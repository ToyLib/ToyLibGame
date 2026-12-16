#include "PlayerHud.h"

namespace onitaiji {

namespace {

const Vector3 kHpColor(0.25f, 0.85f, 0.35f);
const Vector3 kHpLowColor(0.95f, 0.25f, 0.2f); // HP が残り 30% 以下
const Vector3 kMpColor(0.3f, 0.55f, 1.0f);
const Vector3 kMagicReadyColor(1.0f, 0.8f, 0.2f);
const Vector3 kMagicWaitColor(0.55f, 0.45f, 0.25f);

} // namespace

//-----------------------------------------------------------------------------
PlayerHud::PlayerHud(toy::Application* app, toy::kit::HudBindings& hud)
    : mActor(app->GetActorManager()->Create<toy::Actor>())
{
    using namespace toy::kit;
    CreateHudPanel(*mActor, hud, "PlayerStatus", {Vector2(920,602), Vector2(340,98)},
                   Vector3(0.05f, 0.05f, 0.08f), 0.6f);
    auto font = app->GetAssetManager()->GetFont("ToyKit/Font/rounded-mplus-1c-bold.ttf", 18);
    auto gauge = [&](const char* id, float y, const char* label, const Vector3& color) {
        return mActor->CreateComponent<HudGauge>(hud, id, HudGaugeDesc{
            .fallback = {Vector2(932,y), Vector2(316,26)}, .font = font, .label = label, .color = color});
    };
    mHp = gauge("PlayerHP", 611, "HP", kHpColor);
    mMp = gauge("PlayerMP", 639, "MP", kMpColor);
    mMagic = gauge("MagicCooldown", 667, "魔法", kMagicReadyColor);
}

PlayerHud::~PlayerHud()
{
    mActor->DestroyActor();
}

void PlayerHud::SetValues(int hp, int maxHp, int mp, int maxMp)
{
    mHp->SetValue(hp, maxHp);
    mMp->SetValue(mp, maxMp);
    mHp->SetColor(hp * 10 <= maxHp * 3 ? kHpLowColor : kHpColor);
}

void PlayerHud::SetMagicProgress(float ratio)
{
    mMagic->SetRatio(ratio);
    const bool ready = mMagic->Ratio() >= 1.f;
    mMagic->SetColor(ready ? kMagicReadyColor : kMagicWaitColor);
    mMagic->SetText(ready ? "OK" : "...");
}

} // namespace onitaiji
