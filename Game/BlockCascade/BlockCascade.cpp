#include "BlockCascade.h"

#include <string>

namespace blockcascade {
namespace {

const Vector3 Ink{0.86f, 0.95f, 0.92f};
const Vector3 Muted{0.53f, 0.68f, 0.66f};
const Vector3 Empty{0.10f, 0.17f, 0.18f};
const Vector3 Ghost{0.22f, 0.34f, 0.34f};
const std::array Palette{
    Vector3{0.32f, 0.98f, 0.80f}, // I
    Vector3{0.98f, 0.95f, 0.24f}, // O
    Vector3{0.74f, 0.32f, 0.96f}, // T
    Vector3{0.18f, 0.42f, 0.99f}, // J
    Vector3{1.00f, 0.57f, 0.12f}, // L
    Vector3{0.41f, 0.94f, 0.17f}, // S
    Vector3{0.98f, 0.22f, 0.34f}, // Z
};
static_assert(Palette.size() == Shapes.size());
constexpr int PreviewWidth = 4;
constexpr int PreviewHeight = 3;

} // namespace

void Game::InitGame()
{
    SetEnableDebug(false);
    SetSceneStyle({.background = Vector3{0.035f, 0.075f, 0.080f}});
    toygen::Canvas2D canvas(*this);
    const auto size = canvas.Size();
    constexpr float pitch = 29.0f;
    constexpr float boardWidth = Board::Width * pitch + 18.0f;
    constexpr float boardHeight = Board::Height * pitch + 18.0f;
    constexpr float panelGap = 33.0f;
    constexpr float panelWidth = 308.0f;
    const float x = std::max(24.0f, (size.x - boardWidth - panelGap - panelWidth) * 0.5f);
    const float y = std::max(24.0f, (size.y - boardHeight) * 0.5f);
    const toygen::Grid2D grid{Vector2{x + 10.0f, y + 10.0f}, Vector2{pitch, pitch}};
    canvas.Fill(Vector2{x, y}, Vector2{boardWidth, boardHeight},
                Vector3{0.062f, 0.125f, 0.13f});
    mCells.reserve(Board::Width * Board::Height);
    for (int row = 0; row < Board::Height; ++row)
    {
        for (int column = 0; column < Board::Width; ++column)
        {
            mCells.push_back(canvas.Fill(grid.Cell(column, row), Vector2{27.0f, 27.0f}, Empty, 5));
        }
    }

    const float panel = x + boardWidth + panelGap;
    AddHudText(Vector2{panel, y}, "BLOCK CASCADE", Ink, 30);
    AddHudText(Vector2{panel, y + 48}, "Fill entire rows or columns", Muted);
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
    mState = AddHudText(Vector2{panel, y + 284}, "", Ink, 20);
    AddHudText(Vector2{panel, y + 348}, "Left / Right   Move", Muted);
    AddHudText(Vector2{panel, y + 374}, "Up / Z         Rotate", Muted);
    AddHudText(Vector2{panel, y + 400}, "Down / Space  Drop", Muted);
    AddHudText(Vector2{panel, y + 426}, "P              Pause", Muted);
    AddHudText(Vector2{panel, y + 452}, "R              Restart", Muted);
    Refresh();
}

void Game::ProcessInput(const toy::InputState& input)
{
    if (Pressed(input, SDL_SCANCODE_R) || (mBoard.Finished() && Pressed(input, SDL_SCANCODE_RETURN)))
    {
        mBoard.Reset();
        mGravity = 0.0f;
        mPaused = false;
        mLeft.Reset();
        mRight.Reset();
        mDown.Reset();
        return;
    }
    if (Pressed(input, SDL_SCANCODE_P))
    {
        mPaused = !mPaused;
    }
    if (mPaused || mBoard.Finished())
    {
        return;
    }

    const bool left = mLeft.Step(input, SDL_SCANCODE_LEFT, mFrameSeconds);
    const bool right = mRight.Step(input, SDL_SCANCODE_RIGHT, mFrameSeconds);
    if (left != right)
    {
        mBoard.Move(right ? 1 : -1);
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
        mGravity = -mFrameSeconds;
    }
    else if (mDown.Step(input, SDL_SCANCODE_DOWN, mFrameSeconds))
    {
        mBoard.Fall();
        mGravity = -mFrameSeconds;
    }
}

void Game::UpdateGame(float seconds)
{
    mFrameSeconds = std::min(seconds, 0.1f);
    if (!mPaused && !mBoard.Finished())
    {
        const float level = static_cast<float>(std::min<std::uint64_t>(mBoard.Lines() / 6, 13));
        const float interval = std::max(0.10f, 0.67f - 0.045f * level);
        mGravity += mFrameSeconds;
        if (mGravity >= interval)
        {
            mGravity -= interval;
            mBoard.Fall();
        }
    }
    Refresh();
}

void Game::Refresh()
{
    auto display = mBoard.Cells();
    if (!mBoard.Finished())
    {
        const auto active = mBoard.Active();
        const auto ghost = mBoard.Landing();
        for (int i = 0; i < BlocksPerPiece; ++i)
        {
            const auto [x, y] = Block(ghost, i);
            display[y][x] = -1;
        }
        for (int i = 0; i < BlocksPerPiece; ++i)
        {
            const auto [x, y] = Block(active, i);
            display[y][x] = active.shape + 1;
        }
    }
    for (int y = 0; y < Board::Height; ++y)
    {
        for (int x = 0; x < Board::Width; ++x)
        {
            const int cell = display[y][x];
            mCells[y * Board::Width + x].SetColor(cell == 0 ? Empty : cell < 0 ? Ghost : Palette[cell - 1]);
        }
    }

    for (auto& cell : mPreview)
    {
        cell.SetColor(Empty);
    }
    const Piece next{mBoard.Next(), 0, {1, 1}};
    for (int i = 0; i < BlocksPerPiece; ++i)
    {
        const auto [x, y] = Block(next, i);
        mPreview[y * PreviewWidth + x].SetColor(Palette[next.shape]);
    }
    mStats->SetText("Score " + std::to_string(mBoard.Score()) + "   Lines " + std::to_string(mBoard.Lines()));
    if (mBoard.Finished())
    {
        mState->SetText("Board full  /  Enter to restart");
    }
    else
    {
        mState->SetText(mPaused ? "Paused" : "");
    }
}

} // namespace blockcascade
