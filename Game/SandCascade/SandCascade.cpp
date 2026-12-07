#include "SandCascade.h"

#include <string>

namespace sandcascade {
namespace {

const Vector3 Ink{0.96f, 0.91f, 0.80f};
const Vector3 Muted{0.70f, 0.62f, 0.50f};
const Vector3 Empty{0.09f, 0.07f, 0.06f};
const Vector3 White{1.0f, 1.0f, 1.0f};
const std::array<Vector3, Colors> Palette{
    Vector3{0.90f, 0.25f, 0.22f}, // red
    Vector3{0.95f, 0.76f, 0.20f}, // yellow
    Vector3{0.25f, 0.72f, 0.35f}, // green
    Vector3{0.22f, 0.48f, 0.92f}, // blue
};
constexpr std::array<float, Shades> Brightness{0.72f, 0.86f, 0.96f, 1.12f};

constexpr float GrainSize = 5.0f;
constexpr int MoveGrains = 2;
constexpr int PreviewWidth = 4;
constexpr int PreviewHeight = 2;
constexpr Grain Flash = 255; // display-only value, never stored on the board

Vector3 GrainColor(Grain grain)
{
    const auto& color = Palette[ColorOf(grain)];
    const float scale = Brightness[ShadeOf(grain)];
    return Vector3{std::min(1.0f, color.x * scale), std::min(1.0f, color.y * scale),
                   std::min(1.0f, color.z * scale)};
}

} // namespace

void Game::InitGame()
{
    SetEnableDebug(false);
    SetSceneStyle({.background = Vector3{0.055f, 0.043f, 0.038f}});
    toygen::Canvas2D canvas(*this);
    const auto size = canvas.Size();
    constexpr float border = 8.0f;
    constexpr float boardWidth = Width * GrainSize + border * 2.0f;
    constexpr float boardHeight = Height * GrainSize + border * 2.0f;
    constexpr float panelGap = 33.0f;
    constexpr float panelWidth = 308.0f;
    const float x = std::max(24.0f, (size.x - boardWidth - panelGap - panelWidth) * 0.5f);
    const float y = std::max(24.0f, (size.y - boardHeight) * 0.5f);
    canvas.Fill(Vector2{x, y}, Vector2{boardWidth, boardHeight}, Vector3{0.30f, 0.23f, 0.17f});
    canvas.Fill(Vector2{x + border, y + border},
                Vector2{Width * GrainSize, Height * GrainSize}, Empty, 1);

    const toygen::Grid2D grid{Vector2{x + border, y + border}, Vector2{GrainSize, GrainSize}};
    mGrains.reserve(Width * Height);
    for (int row = 0; row < Height; ++row)
    {
        for (int column = 0; column < Width; ++column)
        {
            auto grain = canvas.Fill(grid.Cell(column, row), Vector2{GrainSize, GrainSize}, Empty, 5);
            grain.SetVisible(false);
            mGrains.push_back(grain);
        }
    }

    const float panel = x + boardWidth + panelGap;
    AddHudText(Vector2{panel, y}, "SAND CASCADE", Ink, 30);
    AddHudText(Vector2{panel, y + 48}, "Join both walls with one color", Muted);
    mStats = AddHudText(Vector2{panel, y + 92}, "", Ink, 20);
    AddHudText(Vector2{panel, y + 161}, "NEXT", Muted);
    const toygen::Grid2D preview{Vector2{panel, y + 190.0f}, Vector2{22.0f, 22.0f}};
    for (int row = 0; row < PreviewHeight; ++row)
    {
        for (int column = 0; column < PreviewWidth; ++column)
        {
            mPreview.push_back(canvas.Fill(preview.Cell(column, row), Vector2{20.0f, 20.0f}, Empty, 5));
        }
    }
    mState = AddHudText(Vector2{panel, y + 262}, "", Ink, 20);
    AddHudText(Vector2{panel, y + 348}, "Left / Right   Move", Muted);
    AddHudText(Vector2{panel, y + 374}, "Up / Z         Rotate", Muted);
    AddHudText(Vector2{panel, y + 400}, "Down  Soft drop   Space  Hard drop", Muted);
    AddHudText(Vector2{panel, y + 426}, "P              Pause", Muted);
    AddHudText(Vector2{panel, y + 452}, "R              Restart", Muted);
    Refresh();
}

void Game::Restart()
{
    mBoard.Reset();
    mStepper.Reset();
    mLeft.Reset();
    mRight.Reset();
    mPaused = false;
    mFast = false;
}

void Game::ProcessInput(const toy::InputState& input)
{
    if (Pressed(input, SDL_SCANCODE_R) || (mBoard.Finished() && Pressed(input, SDL_SCANCODE_RETURN)))
    {
        Restart();
        return;
    }
    if (Pressed(input, SDL_SCANCODE_P))
    {
        mPaused = !mPaused;
    }
    mFast = false;
    if (mPaused || mBoard.Finished())
    {
        return;
    }

    const bool left = mLeft.Step(input, SDL_SCANCODE_LEFT, mFrameSeconds);
    const bool right = mRight.Step(input, SDL_SCANCODE_RIGHT, mFrameSeconds);
    if (left != right)
    {
        // Close the last odd grain next to a wall or a pile.
        const int direction = right ? 1 : -1;
        if (!mBoard.Move(direction * MoveGrains))
        {
            mBoard.Move(direction);
        }
    }
    if (Pressed(input, SDL_SCANCODE_UP))
    {
        mBoard.Rotate(1);
    }
    if (Pressed(input, SDL_SCANCODE_Z))
    {
        mBoard.Rotate(-1);
    }
    if (Pressed(input, SDL_SCANCODE_SPACE))
    {
        mBoard.Drop();
    }
    else
    {
        mFast = KeyDown(input, SDL_SCANCODE_DOWN);
    }
}

void Game::UpdateGame(float seconds)
{
    mFrameSeconds = std::min(seconds, 0.1f);
    ++mFrame;
    if (!mPaused)
    {
        for (unsigned steps = mStepper.Advance(mFrameSeconds); steps > 0; --steps)
        {
            mBoard.Tick(mFast);
        }
    }
    Refresh();
}

void Game::Refresh()
{
    Field display = mBoard.Cells();
    if ((mFrame / 4) % 2 == 0)
    {
        for (int index : mBoard.Clearing())
        {
            display[index] = Flash;
        }
    }
    if (!mBoard.Finished())
    {
        const auto active = mBoard.Active();
        for (int block = 0; block < BlocksPerPiece; ++block)
        {
            const auto [left, top] = BlockOrigin(active, block);
            for (int y = 0; y < BlockSize; ++y)
            {
                for (int x = 0; x < BlockSize; ++x)
                {
                    display[(top + y) * Width + left + x] = MakeGrain(active.color, BlockShade(x, y));
                }
            }
        }
    }

    for (std::size_t i = 0; i < display.size(); ++i)
    {
        const Grain grain = display[i];
        if (grain == mShown[i])
        {
            continue;
        }
        mGrains[i].SetVisible(grain != 0);
        if (grain != 0)
        {
            mGrains[i].SetColor(grain == Flash ? White : GrainColor(grain));
        }
        mShown[i] = grain;
    }

    for (auto& cell : mPreview)
    {
        cell.SetColor(Empty);
    }
    const auto next = mBoard.Next();
    for (int i = 0; i < BlocksPerPiece; ++i)
    {
        const auto [x, y] = blockcascade::Block({next.shape, 0, {1, 1}}, i);
        mPreview[y * PreviewWidth + x].SetColor(Palette[next.color]);
    }
    mStats->SetText("Score " + std::to_string(mBoard.Score()) + "   Clears " + std::to_string(mBoard.Clears()) + "   Lv " + std::to_string(mBoard.Level()));
    if (mBoard.Finished())
    {
        mState->SetText("Board full  /  Enter to restart");
    }
    else if (mPaused)
    {
        mState->SetText("Paused");
    }
    else
    {
        mState->SetText(mBoard.Chain() > 1 ? "Chain x" + std::to_string(mBoard.Chain()) : "");
    }
}

} // namespace sandcascade
