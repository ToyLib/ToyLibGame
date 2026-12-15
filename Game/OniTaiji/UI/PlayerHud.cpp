#include "PlayerHud.h"

#include <algorithm>
#include <string>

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
    : mApp(app)
    , mActor(app->GetActorManager()->Create<toy::Actor>())
{
    auto* panel = CreateRect(90, Vector3(0.05f, 0.05f, 0.08f), 0.6f);
    hud.Bind("PlayerStatus", toy::kit::HudSlotType::Panel, {Vector2(920,602), Vector2(340,98)},
        [panel](const toy::UIRect& r, const std::string&) {
            panel->SetOffset(Vector3(r.Left(), r.Top(), 0));
            panel->SetScale(r.size.x, r.size.y);
        }, {}, [panel](bool visible) { panel->SetVisible(visible); });
    BindGauge(hud, mHp, "PlayerHP", 611, "HP", kHpColor);
    BindGauge(hud, mMp, "PlayerMP", 639, "MP", kMpColor);
    BindGauge(hud, mMagic, "MagicCooldown", 667, "魔法", kMagicReadyColor);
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
    mMagic.SetRatio(ratio);
    mMagic.fill->SetColor(ready ? kMagicReadyColor : kMagicWaitColor);
    mMagic.value->SetText(ready ? "OK" : "..."); // 同じ文字なら作り直されない
}

//-----------------------------------------------------------------------------
toy::SpriteComponent* PlayerHud::CreateRect(int order, const Vector3& color, float alpha)
{
    auto* sprite = mActor->CreateComponent<toy::SpriteComponent>(order, toy::VisualLayer::UI);
    sprite->SetTexture(mApp->GetAssetManager()->GetWhite1x1Texture());
    sprite->SetColor(color);
    sprite->SetAlpha(alpha);
    return sprite;
}

toy::TextSpriteComponent* PlayerHud::CreateText()
{
    auto* text = mActor->CreateComponent<toy::TextSpriteComponent>(93);
    text->SetFont(mApp->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 18));
    return text;
}

void PlayerHud::BindGauge(toy::kit::HudBindings& hud, Gauge& gauge, const char* id, float y,
                          const std::string& label, const Vector3& color)
{
    gauge.label = CreateText();
    gauge.track = CreateRect(91, Vector3(0.2f, 0.2f, 0.22f), 0.9f);
    gauge.fill = CreateRect(92, color, 1.0f);
    gauge.value = CreateText();
    hud.Bind(id, toy::kit::HudSlotType::Gauge, {Vector2(932,y), Vector2(316,26)},
        [&gauge, label](const toy::UIRect& rect, const std::string& caption) {
            gauge.label->SetText(caption.empty() ? label : caption);
            gauge.Place(rect);
        }, {}, [&gauge](bool visible) {
            gauge.visible = visible;
            gauge.label->SetVisible(visible);
            gauge.value->SetVisible(visible);
            gauge.track->SetVisible(visible);
            gauge.fill->SetVisible(visible && gauge.ratio > 0.f);
        });
}

void PlayerHud::Gauge::Place(const toy::UIRect& rect)
{
    // 標準の 316×26 を基準に、文字は縦横比を保ち、余った幅をバーに割り当てる。
    const float scale = std::min(rect.size.x / 316.f, rect.size.y / 26.f);
    const float left = rect.Left() + 40 * scale;
    const float top = rect.Top() + (rect.size.y - 26 * scale) * .5f;
    width = rect.size.x - 136 * scale;
    height = rect.size.y * (16.f / 26.f);
    label->SetOffset(Vector3(rect.Left(), top, 0));
    value->SetOffset(Vector3(left + width + 10 * scale, top, 0));
    label->SetScale(scale, scale);
    value->SetScale(scale, scale);
    const Vector3 bar(left, rect.Top() + (rect.size.y - height) * .5f, 0);
    track->SetOffset(bar);
    track->SetScale(width, height);
    fill->SetOffset(bar);
    SetRatio(ratio);
}

void PlayerHud::Gauge::SetRatio(float progress)
{
    ratio = progress;
    fill->SetScale(width * ratio, height);
    fill->SetVisible(visible && ratio > 0.f);
}

void PlayerHud::UpdateGauge(Gauge& gauge, int value, int max)
{
    const float ratio = max > 0 ? Math::Clamp(static_cast<float>(value) / static_cast<float>(max), 0.0f, 1.0f) : 0.0f;
    gauge.SetRatio(ratio);

    if (value == gauge.shownValue && max == gauge.shownMax) return;
    gauge.shownValue = value;
    gauge.shownMax   = max;
    gauge.value->SetText(std::to_string(value) + "/" + std::to_string(max));
}

} // namespace onitaiji
