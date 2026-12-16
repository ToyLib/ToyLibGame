#include "KitHUD/HudWidgets.h"
#include "HudWidgetBinding.h"
#include "Asset/AssetManager.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Graphics/Sprite/TextSpriteComponent.h"
#include <algorithm>

namespace toy::kit {

// HUD の再配置や表示判定が、破棄済みの Actor に触れないようにする。
void detail::BindWidget(Actor& owner, HudBindings& hud, std::string id, HudSlotType type,
                UIRect fallback, HudBindings::Apply apply, HudBindings::Visible visible,
                HudBindings::Show show)
{
    auto handle = owner.GetHandle();
    hud.Bind(std::move(id), type, fallback,
        [handle, apply = std::move(apply)](const UIRect& rect, const std::string& label) {
            if (handle.Resolve()) apply(rect, label);
        },
        [handle, visible = std::move(visible)] { return handle.Resolve() && (!visible || visible()); },
        [handle, show = std::move(show)](bool enabled) { if (handle.Resolve()) show(enabled); });
}

namespace {
SpriteComponent* Rect(Actor& owner, int order, const Vector3& color, float alpha)
{
    auto* sprite = owner.CreateComponent<SpriteComponent>(order, VisualLayer::UI);
    sprite->SetTexture(owner.GetApp()->GetAssetManager()->GetWhite1x1Texture());
    sprite->SetColor(color);
    sprite->SetAlpha(alpha);
    return sprite;
}
} // namespace

SpriteComponent* CreateHudPanel(Actor& owner, HudBindings& hud, std::string id, UIRect fallback,
    const Vector3& color, float alpha, int order, HudBindings::Visible visible)
{
    auto* panel = Rect(owner, order, color, alpha);
    detail::BindWidget(owner, hud, std::move(id), HudSlotType::Panel, fallback,
        [panel](const UIRect& r, const std::string&) {
            panel->SetOffset(Vector3(r.Left(), r.Top(), 0));
            panel->SetScale(r.size.x, r.size.y);
        }, std::move(visible), [panel](bool show) { panel->SetVisible(show); });
    return panel;
}

TextSpriteComponent* CreateHudText(Actor& owner, HudBindings& hud, std::string id, UIRect fallback,
    std::shared_ptr<TextFont> font, HudBindings::Visible visible, int order)
{
    auto* text = owner.CreateComponent<TextSpriteComponent>(order);
    text->SetFont(std::move(font));
    detail::BindWidget(owner, hud, std::move(id), HudSlotType::Text, fallback,
        [text, fallback](const UIRect& rect, const std::string&) {
            text->SetOffset(Vector3(rect.Left(), rect.Top(), 0));
            const auto size = fallback.size;
            const float scale = size.x > 0 && size.y > 0
                ? std::min(rect.size.x / size.x, rect.size.y / size.y) : 1.f;
            text->SetScale(scale, scale);
        }, std::move(visible), [text](bool show) { text->SetVisible(show); });
    return text;
}

HudGauge::HudGauge(Actor* owner, HudBindings& hud, std::string id, const HudGaugeDesc& desc,
                   HudBindings::Visible visible)
    : Component(owner), mState(std::make_unique<detail::GaugeState>())
{
    mLabel = owner->CreateComponent<TextSpriteComponent>(desc.order + 2);
    mLabel->SetFont(desc.font);
    mTrack = Rect(*owner, desc.order, desc.trackColor, desc.trackAlpha);
    mFill = Rect(*owner, desc.order + 1, desc.color, 1.f);
    mFill->SetVisible(false);
    mValue = owner->CreateComponent<TextSpriteComponent>(desc.order + 2);
    mValue->SetFont(desc.font);
    detail::BindWidget(*owner, hud, std::move(id), HudSlotType::Gauge, desc.fallback,
        [this, label = desc.label](const UIRect& rect, const std::string& caption) {
            mLabel->SetText(caption.empty() ? label : caption);
            Place(rect);
        }, std::move(visible), [this](bool show) { Show(show); });
}

void HudGauge::Place(const UIRect& rect)
{
    const float scale = mState->Resize(rect);
    const float left = rect.Left() + 40 * scale;
    const float top = rect.Top() + (rect.size.y - 26 * scale) * .5f;
    mLabel->SetOffset(Vector3(rect.Left(), top, 0));
    mValue->SetOffset(Vector3(left + mState->width + 10 * scale, top, 0));
    mLabel->SetScale(scale, scale);
    mValue->SetScale(scale, scale);
    const Vector3 bar(left, rect.Top() + (rect.size.y - mState->height) * .5f, 0);
    mTrack->SetOffset(bar);
    mTrack->SetScale(mState->width, mState->height);
    mFill->SetOffset(bar);
    UpdateFill();
}

void HudGauge::Show(bool visible)
{
    mState->visible = visible;
    mLabel->SetVisible(visible);
    mValue->SetVisible(visible);
    mTrack->SetVisible(visible);
    UpdateFill();
}

HudGauge::~HudGauge() = default;
float HudGauge::Ratio() const { return mState->ratio; }

void HudGauge::UpdateFill()
{
    mFill->SetScale(mState->FillWidth(), mState->height);
    mFill->SetVisible(mState->IsFillVisible());
}

void HudGauge::SetRatio(float ratio)
{
    mState->SetRatio(ratio);
    UpdateFill();
}

void HudGauge::SetColor(const Vector3& color) { mFill->SetColor(color); }

void HudGauge::SetText(const std::string& text)
{
    mShown.reset();
    mValue->SetText(text);
}

void HudGauge::SetValue(int value, int maximum)
{
    mState->SetValue(value, maximum);
    UpdateFill();
    if (mShown == std::pair{value, maximum}) return;
    mShown.emplace(value, maximum);
    mValue->SetText(std::to_string(value) + "/" + std::to_string(maximum));
}

} // namespace toy::kit
