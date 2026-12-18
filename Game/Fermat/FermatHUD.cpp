#include "FermatHUD.h"
#include "FermatFieldComponent.h"
#include "Math/LatticePoints.h"
#include "Math/SearchEngine.h"

#include "Asset/AssetManager.h"
#include "Engine/Core/Application.h"
#include "Graphics/Sprite/TextSpriteComponent.h"
#include "Render/IRenderer.h"

#include <string>
#include <iomanip>
#include <sstream>

namespace fermat {
namespace {

constexpr float Margin = 24.0f;
constexpr std::size_t Title = 0;
constexpr std::size_t Subtitle = 1;
constexpr std::size_t Stats = 2;
constexpr std::size_t Controls = 3;
constexpr std::size_t Quote = 4;
constexpr std::size_t Search = 5;

} // namespace

FermatHUD::FermatHUD(toy::Application* app, const FermatFieldComponent& field)
    : toy::Actor(app)
{
    auto* assets = app->GetAssetManager();
    const auto smallFont = assets->GetFont(toy::Mount::ToyKit, "Font/Hermit-Bold.otf", 16);
    const auto titleFont = assets->GetFont(toy::Mount::ToyKit, "Font/Hermit-Bold.otf", 28);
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
                          "Space  Pause/Resume     R  Restart Search     2-8  Exponent\n"
                          "M  Mode     G  Grid     S  Surface     H  HUD");
    }
    else
    {
        controls->SetFormat("AUTOPLAY / {}\nSpace  Pause/Resume     R  Restart Search\n"
                            "Tab  Interactive     G  Grid     S  Surface     H  HUD",
                            std::string{phase});
    }
    // 行数が変わっても、テキストの実際の高さから左下の位置を求める。
    if (const auto texture = controls->GetTexture())
    {
        const float height = GetApp()->GetRenderer()->GetVirtualHeight();
        controls->SetOffset(Vector3{Margin, height - Margin - texture->GetHeight(), 0.0f});
    }
}

void FermatHUD::SetTitleOpacity(float opacity)
{
    mText[Title]->SetAlpha(opacity);
    mText[Subtitle]->SetAlpha(opacity);
}

void FermatHUD::Refresh(const FermatFieldComponent& field)
{
    auto* stats = mText[Stats];
    stats->SetFormat("EXPONENT        {}\nDISPLAY RANGE   1-{}\nDISPLAY EXACT   {}\nMODE            {}",
                     field.GetExponent(), DisplayRange, field.GetExactCount(),
                     std::string{field.GetLatticeModeName()});
    if (const auto texture = stats->GetTexture())
    {
        const float width = GetApp()->GetRenderer()->GetVirtualWidth();
        stats->SetOffset(Vector3{width - Margin - texture->GetWidth(), Margin, 0.0f});
    }
}

void FermatHUD::RefreshSearch(const SearchSnapshot& snapshot)
{
    if (!mVisible)
    {
        return;
    }

    std::ostringstream text;
    switch (snapshot.status)
    {
        case SearchStatus::Running: text << "SEARCH / RUNNING"; break;
        case SearchStatus::Paused: text << "SEARCH / PAUSED"; break;
        case SearchStatus::LimitReached: text << "SEARCH / LIMIT REACHED"; break;
    }
    text << "\nSEARCH RANGE    ";
    if (snapshot.completedRange == 0)
    {
        text << '-';
    }
    else
    {
        text << "1-" << snapshot.completedRange;
    }
    // 完了済みの範囲に加え、次の b の行でどこまで a を調べたかを表示する。
    if (snapshot.completedInRow > 0)
    {
        const auto next = snapshot.completedRange + 1;
        text << "\nB " << next << "  A " << snapshot.completedInRow << '/' << next;
    }
    else
    {
        text << "\n";
    }
    text << "\nTESTED          " << snapshot.tested
         << "\nTESTS/S         " << snapshot.testsPerSecond
         << "\nSEARCH EXACT    " << snapshot.exact
         << "\nCLOSEST         ";
    if (snapshot.closest)
    {
        const auto& point = *snapshot.closest;
        text << '(' << point.a << ", " << point.b << ", " << point.c << ')'
             << "\nDISTANCE        " << std::scientific << std::setprecision(3) << point.distance;
    }
    else
    {
        text << '-';
    }

    auto* search = mText[Search];
    search->SetText(text.str());
    if (const auto texture = search->GetTexture())
    {
        const float width = GetApp()->GetRenderer()->GetVirtualWidth();
        search->SetOffset(Vector3{width - Margin - texture->GetWidth(), Margin + 96.0f, 0.0f});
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
