#include "PlayerHud.h"

#include <string>

namespace onitaiji {

namespace {

// 仮想スクリーン(1280x720)上の配置
constexpr float kPanelX      = 920.0f;
constexpr float kPanelY      = 602.0f;
constexpr float kPanelWidth  = 340.0f;
constexpr float kPanelHeight = 98.0f;
constexpr float kLabelX      = kPanelX + 12.0f;
constexpr float kBarX        = kPanelX + 52.0f;
constexpr float kBarWidth    = 180.0f;
constexpr float kBarHeight   = 16.0f;
constexpr float kValueX      = kBarX + kBarWidth + 10.0f;

const Vector3 kHpColor(0.25f, 0.85f, 0.35f);
const Vector3 kHpLowColor(0.95f, 0.25f, 0.2f); // HP が残り 30% 以下
const Vector3 kMpColor(0.3f, 0.55f, 1.0f);
const Vector3 kMagicReadyColor(1.0f, 0.8f, 0.2f);
const Vector3 kMagicWaitColor(0.55f, 0.45f, 0.25f);

} // namespace

//-----------------------------------------------------------------------------
PlayerHud::PlayerHud(toy::Application* app)
    : mApp(app)
    , mActor(app->GetActorManager()->Create<toy::Actor>())
{
    CreateRect(90, kPanelX, kPanelY, kPanelWidth, kPanelHeight, Vector3(0.05f, 0.05f, 0.08f), 0.6f);
    mHp = CreateGauge(kPanelY + 14.0f, "HP", kHpColor);
    mMp = CreateGauge(kPanelY + 42.0f, "MP", kMpColor);
    mMagic = CreateGauge(kPanelY + 70.0f, "魔法", kMagicReadyColor);
}

PlayerHud::~PlayerHud()
{
    mActor->DestroyActor();
}

//-----------------------------------------------------------------------------
void PlayerHud::SetValues(int hp, int maxHp, int mp, int maxMp)
{
    UpdateGauge(mHp, hp, maxHp);
    UpdateGauge(mMp, mp, maxMp);
    mHp.fill->SetColor(hp * 10 <= maxHp * 3 ? kHpLowColor : kHpColor);
}

//-----------------------------------------------------------------------------
void PlayerHud::SetMagicProgress(float ratio)
{
    ratio = Math::Clamp(ratio, 0.0f, 1.0f);
    const bool ready = ratio >= 1.0f;
    mMagic.fill->SetScale(kBarWidth * ratio, kBarHeight);
    mMagic.fill->SetVisible(ratio > 0.0f);
    mMagic.fill->SetColor(ready ? kMagicReadyColor : kMagicWaitColor);
    mMagic.value->SetText(ready ? "OK" : "..."); // 同じ文字なら作り直されない
}

//-----------------------------------------------------------------------------
toy::SpriteComponent* PlayerHud::CreateRect(int drawOrder, float x, float y, float width, float height,
                                            const Vector3& color, float alpha)
{
    auto* sprite = mActor->CreateComponent<toy::SpriteComponent>(drawOrder, toy::VisualLayer::UI);
    sprite->SetTexture(mApp->GetAssetManager()->GetWhite1x1Texture());
    sprite->SetOffset(Vector3(x, y, 0.0f));
    sprite->SetScale(width, height); // 1x1 テクスチャなので倍率がそのまま大きさになる
    sprite->SetColor(color);
    sprite->SetAlpha(alpha);
    return sprite;
}

toy::TextSpriteComponent* PlayerHud::CreateText(float x, float y, const std::string& text)
{
    auto* sprite = mActor->CreateComponent<toy::TextSpriteComponent>(93);
    sprite->SetFont(mApp->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 18));
    sprite->SetOffset(Vector3(x, y, 0.0f));
    sprite->SetColor(Vector3(1.0f, 1.0f, 1.0f));
    sprite->SetText(text);
    return sprite;
}

PlayerHud::Gauge PlayerHud::CreateGauge(float y, const std::string& label, const Vector3& color)
{
    CreateText(kLabelX, y - 5.0f, label);
    CreateRect(91, kBarX, y, kBarWidth, kBarHeight, Vector3(0.2f, 0.2f, 0.22f), 0.9f);

    Gauge gauge;
    gauge.fill  = CreateRect(92, kBarX, y, kBarWidth, kBarHeight, color, 1.0f);
    gauge.value = CreateText(kValueX, y - 5.0f, " ");
    return gauge;
}

void PlayerHud::UpdateGauge(Gauge& gauge, int value, int max)
{
    const float ratio = max > 0 ? Math::Clamp(static_cast<float>(value) / static_cast<float>(max), 0.0f, 1.0f) : 0.0f;
    gauge.fill->SetScale(kBarWidth * ratio, kBarHeight);
    gauge.fill->SetVisible(ratio > 0.0f);

    if (value == gauge.shownValue && max == gauge.shownMax) return;
    gauge.shownValue = value;
    gauge.shownMax   = max;
    gauge.value->SetText(std::to_string(value) + "/" + std::to_string(max));
}

} // namespace onitaiji
