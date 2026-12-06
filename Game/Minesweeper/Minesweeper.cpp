#include "Minesweeper.h"

#include "Asset/Material/Texture.h"
#include "Graphics/Sprite/TextSpriteComponent.h"

#include <cstdlib>
#include <string>
#include <string_view>

namespace minesweeper {
namespace {

const Vector3 Desktop{0.095f, 0.31f, 0.31f};
const Vector3 Panel{0.76f, 0.77f, 0.73f};
const Vector3 TileFace{0.82f, 0.83f, 0.78f};
const Vector3 TileOpen{0.72f, 0.73f, 0.69f};
const Vector3 White{0.98f, 0.98f, 0.94f};
const Vector3 Shadow{0.34f, 0.37f, 0.36f};
const Vector3 Ink{0.09f, 0.14f, 0.15f};
const Vector3 Purple{0.29f, 0.20f, 0.39f};
const Vector3 Red{0.94f, 0.30f, 0.28f};
const Vector3 CounterFace{0.17f, 0.11f, 0.15f};
const std::array NumberColors{
    Vector3{0.08f, 0.23f, 0.74f}, Vector3{0.05f, 0.36f, 0.14f},
    Vector3{0.68f, 0.09f, 0.09f}, Vector3{0.29f, 0.13f, 0.55f},
    Vector3{0.45f, 0.15f, 0.06f}, Vector3{0.02f, 0.35f, 0.39f},
    Ink, Vector3{0.34f, 0.30f, 0.26f},
};
constexpr float SideX = 818.0f;
constexpr float LevelY = 132.0f;
constexpr float LevelStep = 44.0f;
constexpr float ButtonWidth = 232.0f;
constexpr float ButtonHeight = 36.0f;
constexpr float RestartY = 464.0f;
constexpr float FieldWidth = 760.0f;
constexpr float FieldHeight = 440.0f;
const Vector2 FieldOffset{24.0f, 84.0f};
constexpr std::array LevelNames{"1  Beginner", "2  Intermediate", "3  Expert"};
static_assert(LevelNames.size() == std::size(Levels));

constexpr int IconSize = 9;
using Icon = std::array<std::string_view, IconSize>;

std::shared_ptr<toy::Texture> MakeIcon(const Icon& art)
{
    constexpr std::array<Uint8, 4> transparent{0, 0, 0, 0};
    constexpr std::array<Uint8, 4> ink{23, 36, 38, 255};
    constexpr std::array<Uint8, 4> red{174, 23, 23, 255};
    constexpr std::array<Uint8, 4> shine{245, 247, 237, 255};
    std::array<std::array<Uint8, 4>, IconSize * IconSize> pixels{};
    for (int y = 0; y < IconSize; ++y)
    {
        for (int x = 0; x < IconSize; ++x)
        {
            const char pixel = art[y][x];
            pixels[y * IconSize + x] = pixel == 'R' ? red : pixel == '#' ? ink :
                                       pixel == '+' ? shine : transparent;
        }
    }
    auto texture = std::make_shared<toy::Texture>();
    texture->LoadFromMemory(pixels.data(), IconSize, IconSize);
    return texture;
}

bool Inside(Vector2 point, Vector2 origin, Vector2 size)
{
    return point.x >= origin.x && point.y >= origin.y &&
           point.x < origin.x + size.x && point.y < origin.y + size.y;
}

std::string Digits(int value)
{
    value = std::clamp(value, -99, 999);
    auto digits = std::to_string(std::abs(value));
    if (value < 0)
    {
        return "-" + std::string(2 - digits.size(), '0') + digits;
    }
    return std::string(3 - digits.size(), '0') + digits;
}

} // namespace

void Game::InitGame()
{
    SetEnableDebug(false);
    SetSceneStyle({.background = Desktop});
    toygen::Canvas2D canvas(*this);
    const auto size = canvas.Size();
    mOrigin = Vector2{(size.x - 1074.0f) / 2.0f, (size.y - 568.0f) / 2.0f};

    canvas.Fill(mOrigin + Vector2{8, 9}, Vector2{1074, 568}, Ink);
    canvas.Fill(mOrigin, Vector2{1074, 568}, White, 1);
    canvas.Fill(mOrigin + Vector2{2, 2}, Vector2{1070, 564}, Panel, 2);
    canvas.Fill(mOrigin + Vector2{6, 6}, Vector2{1062, 56}, Purple, 3);
    AddHudText(mOrigin + Vector2{24, 16}, "MINESWEEPER", White, 30);

    canvas.Fill(mOrigin + FieldOffset - Vector2{3, 3}, Vector2{766, 446}, White, 3);
    canvas.Fill(mOrigin + FieldOffset - Vector2{3, 3}, Vector2{763, 443}, Shadow, 4);
    canvas.Fill(mOrigin + FieldOffset, Vector2{FieldWidth, FieldHeight}, Vector3{0.62f, 0.65f, 0.61f}, 5);
    canvas.Fill(mOrigin + Vector2{800, 84}, Vector2{2, 440}, Shadow, 3);

    AddHudText(mOrigin + Vector2{SideX, 87}, "FIELD SIZE", Ink, 19);
    for (int i = 0; i < static_cast<int>(LevelNames.size()); ++i)
    {
        const Vector2 position = mOrigin + Vector2{SideX, LevelY + i * LevelStep};
        canvas.Fill(position, Vector2{ButtonWidth, ButtonHeight}, Shadow, 3);
        canvas.Fill(position, Vector2{ButtonWidth - 2, ButtonHeight - 2}, White, 4);
        mLevelButtons.push_back(canvas.Fill(position + Vector2{2, 2}, Vector2{ButtonWidth - 4, ButtonHeight - 4}, TileFace, 5));
        AddHudText(position + Vector2{12, 8}, LevelNames[i], Ink, 16);
    }

    AddHudText(mOrigin + Vector2{SideX, 283}, "MINES", Ink);
    AddHudText(mOrigin + Vector2{SideX + 128, 283}, "TIME", Ink);
    canvas.Fill(mOrigin + Vector2{SideX, 308}, Vector2{104, 48}, CounterFace, 3);
    canvas.Fill(mOrigin + Vector2{SideX + 128, 308}, Vector2{104, 48}, CounterFace, 3);
    mCounter = AddHudText(mOrigin + Vector2{SideX + 21, 310}, "", Red, 34);
    mTimer = AddHudText(mOrigin + Vector2{SideX + 149, 310}, "", Red, 34);

    const Vector2 restart = mOrigin + Vector2{SideX, RestartY};
    canvas.Fill(restart, Vector2{ButtonWidth, 60}, Shadow, 3);
    canvas.Fill(restart, Vector2{ButtonWidth - 2, 58}, White, 4);
    canvas.Fill(restart + Vector2{2, 2}, Vector2{ButtonWidth - 4, 56}, TileFace, 5);
    AddHudText(restart + Vector2{39, 16}, "New field [R]", Ink, 19);
    mStatus = AddHudText(mOrigin + Vector2{SideX, 389}, "", Ink, 17);

    AddHudText(mOrigin + Vector2{24, 536},
               "Left: open / clear around number     Right: flag", Ink, 16);
    mFlagIcon = MakeIcon({
        "....#....",
        "...R#....",
        "..RR#....",
        ".RRR#....",
        "....#....",
        "....#....",
        "...###...",
        "..#####..",
        ".........",
    });
    mMineIcon = MakeIcon({
        "....#....",
        ".#..#..#.",
        "..#####..",
        "..#+###..",
        "#########",
        "..#####..",
        "..#####..",
        ".#..#..#.",
        "....#....",
    });
    Reset(0);
}

void Game::ShutdownGame()
{
    mFlagIcon.reset();
    mMineIcon.reset();
}

void Game::Reset(int difficulty)
{
    mBoard.Reset(Levels[difficulty]);
    mSeconds = 0.0f;
    mShownSeconds = -1;
    if (!mTileActor || difficulty != mDifficulty)
    {
        mDifficulty = difficulty;
        BuildTiles();
    }
    for (int i = 0; i < static_cast<int>(mLevelButtons.size()); ++i)
    {
        mLevelButtons[i].SetColor(i == difficulty ? Vector3{0.68f, 0.65f, 0.79f} : TileFace);
    }
    Refresh();
    RefreshTimer();
}

void Game::BuildTiles()
{
    if (mTileActor)
    {
        mTileActor->SetState(toy::Actor::State::Dead);
    }
    mTileActor = CreateActor<toy::Actor>();
    mTiles.clear();
    const auto level = Levels[mDifficulty];
    mPitch = mDifficulty == 0 ? 42.0f : mDifficulty == 1 ? 26.0f : 24.0f;
    mGrid = mOrigin + FieldOffset + Vector2{
        (FieldWidth - level.columns * mPitch) / 2.0f,
        (FieldHeight - level.rows * mPitch) / 2.0f,
    };
    const auto texture = GetAssetManager()->GetWhite1x1Texture();
    const int fontSize = mDifficulty == 0 ? 27 : 17;
    const auto font = GetSysAssetManager()->GetFont("Hermit-Bold.otf", fontSize);

    for (int i = 0; i < static_cast<int>(mBoard.Cells().size()); ++i)
    {
        const Vector2 position = mGrid + Vector2{
            (i % level.columns) * mPitch, (i / level.columns) * mPitch,
        };
        auto fill = [&](int order, float offset, float size, const Vector3& color)
        {
            auto* sprite = mTileActor->CreateComponent<toy::SpriteComponent>(order);
            sprite->SetTexture(texture);
            sprite->SetIsTopLeft(true);
            sprite->SetOffset(Vector3{position.x + offset, position.y + offset, 0});
            sprite->SetScale(size, size);
            sprite->SetColor(color);
            return sprite;
        };
        fill(10, 0, mPitch, Shadow);
        auto* highlight = fill(11, 0, mPitch - 2, White);
        auto* face = fill(12, 2, mPitch - 4, TileFace);
        auto* glyph = mTileActor->CreateComponent<toy::TextSpriteComponent>(13);
        glyph->SetFont(font);
        glyph->SetIsTopLeft(true);
        glyph->SetOffset(Vector3{position.x + (mPitch - fontSize * 0.60f) / 2.0f,
                                 position.y + (mPitch - fontSize) / 2.0f, 0});
        auto* icon = mTileActor->CreateComponent<toy::SpriteComponent>(14);
        const float iconScale = mDifficulty == 0 ? 3.0f : 2.0f;
        const float inset = (mPitch - IconSize * iconScale) / 2.0f;
        icon->SetIsTopLeft(true);
        icon->SetOffset(Vector3{position.x + inset, position.y + inset, 0});
        icon->SetScale(iconScale, iconScale);
        mTiles.push_back({highlight, face, glyph, icon});
    }
}

std::optional<int> Game::TileAt(Vector2 pointer) const
{
    const auto level = Levels[mDifficulty];
    if (!Inside(pointer, mGrid, Vector2{level.columns * mPitch, level.rows * mPitch}))
    {
        return std::nullopt;
    }
    const auto delta = pointer - mGrid;
    return static_cast<int>(delta.y / mPitch) * level.columns + static_cast<int>(delta.x / mPitch);
}

void Game::ProcessInput(const toy::InputState& input)
{
    constexpr std::array levelKeys{SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3};
    for (int i = 0; i < static_cast<int>(levelKeys.size()); ++i)
    {
        if (Pressed(input, levelKeys[i]))
        {
            Reset(i);
            return;
        }
    }
    if (Pressed(input, SDL_SCANCODE_R))
    {
        Reset(mDifficulty);
        return;
    }

    const bool left = MousePressed(input, SDL_BUTTON_LEFT);
    const bool right = MousePressed(input, SDL_BUTTON_RIGHT);
    if (!left && !right)
    {
        return;
    }
    const auto pointer = Pointer(input);
    if (!pointer)
    {
        return;
    }
    if (const auto tile = TileAt(*pointer))
    {
        if (left)
        {
            mBoard.Open(*tile);
        }
        else
        {
            mBoard.Flag(*tile);
        }
        Refresh();
        return;
    }
    if (left)
    {
        for (int i = 0; i < static_cast<int>(LevelNames.size()); ++i)
        {
            if (Inside(*pointer, mOrigin + Vector2{SideX, LevelY + i * LevelStep}, Vector2{ButtonWidth, ButtonHeight}))
            {
                Reset(i);
                return;
            }
        }
        if (Inside(*pointer, mOrigin + Vector2{SideX, RestartY}, Vector2{ButtonWidth, 60}))
        {
            Reset(mDifficulty);
        }
    }
}

void Game::UpdateGame(float seconds)
{
    if (mBoard.Status() == Phase::Playing)
    {
        mSeconds = std::min(999.0f, mSeconds + seconds);
        RefreshTimer();
    }
}

void Game::RefreshTimer()
{
    const int seconds = static_cast<int>(mSeconds);
    if (seconds != mShownSeconds)
    {
        mTimer->SetText(Digits(seconds));
        mShownSeconds = seconds;
    }
}

void Game::Refresh()
{
    const auto phase = mBoard.Status();
    const bool lost = phase == Phase::Lost;
    const auto& cells = mBoard.Cells();
    for (int i = 0; i < static_cast<int>(cells.size()); ++i)
    {
        const auto& cell = cells[i];
        const auto& tile = mTiles[i];
        const bool wrongFlag = lost && cell.flagged && !cell.mine;
        const bool flat = cell.open || (lost && cell.mine && !cell.flagged) || wrongFlag;
        tile.highlight->SetColor(flat ? TileOpen : White);
        tile.highlight->SetScale(flat ? mPitch - 1 : mPitch - 2, flat ? mPitch - 1 : mPitch - 2);
        tile.face->SetColor(i == mBoard.Hit() ? Red : flat ? TileOpen : TileFace);

        std::string glyph;
        Vector3 color = Ink;
        if (wrongFlag)
        {
            glyph = "X";
            color = NumberColors[2];
        }
        else if (cell.open && cell.neighbors > 0)
        {
            glyph = std::to_string(cell.neighbors);
            color = NumberColors[cell.neighbors - 1];
        }
        const auto icon = cell.flagged && !wrongFlag ? mFlagIcon :
                          lost && cell.mine ? mMineIcon : nullptr;
        tile.icon->SetTexture(icon);
        if (tile.glyph->GetText() != glyph)
        {
            if (tile.glyph->GetColor() != color)
            {
                tile.glyph->SetText("");
                tile.glyph->SetColor(color);
            }
            tile.glyph->SetText(glyph);
        }
    }
    mCounter->SetText(Digits(mBoard.Remaining()));
    switch (phase)
    {
    case Phase::Ready:   mStatus->SetText("Ready to sweep"); break;
    case Phase::Playing: mStatus->SetText("Sweep in progress"); break;
    case Phase::Won:     mStatus->SetText("Field cleared!"); break;
    case Phase::Lost:    mStatus->SetText("Mine hit!"); break;
    }
}

} // namespace minesweeper
