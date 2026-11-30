#include "FermatHUD.h"
#include "FermatFieldComponent.h"
#include "Math/LatticePoints.h"

#include "Asset/AssetManager.h"
#include "Engine/Core/Application.h"
#include "Graphics/Sprite/TextSpriteComponent.h"
#include "Render/IRenderer.h"

#include <string>

namespace fermat {
namespace {

constexpr float Margin = 24.0f;
constexpr std::size_t Title = 0;
constexpr std::size_t Subtitle = 1;
constexpr std::size_t Stats = 2;
constexpr std::size_t Controls = 3;
constexpr std::size_t Quote = 4;

} // namespace

FermatHUD::FermatHUD(toy::Application* app, const FermatFieldComponent& field)
    : toy::Actor(app)
{
    auto* assets = app->GetSysAssetManager();
    const auto smallFont = assets->GetFont("Hermit-Bold.otf", 16);
    const auto titleFont = assets->GetFont("Hermit-Bold.otf", 28);
    const Vector3 color{165.0f / 255.0f, 182.0f / 255.0f, 204.0f / 255.0f};
    for (auto& text : mText)
    {
        text = CreateComponent<toy::TextSpriteComponent>();
        text->SetIsTopLeft(true);
        text->SetColor(color);
        text->SetFont(smallFont);
    }

    mText[Title]->SetFont(titleFont);
    mText[Title]->SetText("F E R M A T");
    mText[Title]->SetOffset(Vector3{Margin, Margin, 0.0f});
    mText[Subtitle]->SetText("THE INFINITE SEARCH");
    mText[Subtitle]->SetOffset(Vector3{Margin, Margin + 34.0f, 0.0f});

    SetDemoPhase({});
    mText[Quote]->SetText("The answer does not exist.\nYet the search continues.");

    const auto* renderer = app->GetRenderer();
    const float width = renderer->GetVirtualWidth();
    const float height = renderer->GetVirtualHeight();
    if (const auto texture = mText[Quote]->GetTexture())
    {
        mText[Quote]->SetOffset(Vector3{width - Margin - texture->GetWidth(),
                                      height - Margin - texture->GetHeight(), 0.0f});
    }
    Refresh(field);
}

void FermatHUD::SetDemoPhase(std::string_view phase)
{
    auto* controls = mText[Controls];
    if (phase.empty())
    {
        controls->SetText("Tab  Autoplay     Drag  Orbit     Wheel  Zoom\n"
                          "2-8  Exponent     M  Mode     G  Grid     S  Surface     H  HUD");
    }
    else
    {
        controls->SetFormat("AUTOPLAY / {}\nTab  Interactive     G  Grid     S  Surface     H  HUD",
                            std::string{phase});
    }
    if (const auto texture = controls->GetTexture())
    {
        const float height = GetApp()->GetRenderer()->GetVirtualHeight();
        controls->SetOffset(Vector3{Margin, height - Margin - texture->GetHeight(), 0.0f});
    }
}

void FermatHUD::Refresh(const FermatFieldComponent& field)
{
    auto* stats = mText[Stats];
    stats->SetFormat("EXPONENT        {}\nDISPLAY RANGE   1-{}\nEXACT           {}\nMODE            {}",
                     field.GetExponent(), DisplayRange, field.GetExactCount(),
                     std::string{field.GetLatticeModeName()});
    if (const auto texture = stats->GetTexture())
    {
        const float width = GetApp()->GetRenderer()->GetVirtualWidth();
        stats->SetOffset(Vector3{width - Margin - texture->GetWidth(), Margin, 0.0f});
    }
}

void FermatHUD::ToggleVisible()
{
    mVisible = !mVisible;
    for (auto* text : mText)
    {
        text->SetVisible(mVisible);
    }
}

} // namespace fermat
