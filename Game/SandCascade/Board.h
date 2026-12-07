#pragma once

#include "BlockCascade/Board.h" // piece shapes

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

namespace sandcascade {

using blockcascade::BlocksPerPiece;
using blockcascade::Cell;
using blockcascade::Shapes;

inline constexpr int Colors = 4;
inline constexpr int Shades = 4;
inline constexpr int BlockSize = 6; // grains along one edge of a piece block
inline constexpr int Width = 10 * BlockSize;
inline constexpr int Height = 20 * BlockSize;

// 0 is empty. Other values carry a color and a fixed shade that travels with the grain.
using Grain = std::uint8_t;
using Field = std::array<Grain, Width * Height>;

inline constexpr Grain MakeGrain(int color, int shade)
{
    return static_cast<Grain>(1 + color * Shades + shade);
}
inline constexpr int ColorOf(Grain grain) { return (grain - 1) / Shades; }
inline constexpr int ShadeOf(Grain grain) { return (grain - 1) % Shades; }

struct Piece
{
    int shape;
    int color;
    int turn;
    Cell position; // in grains
};

// Top-left grain of one of the piece's blocks.
inline Cell BlockOrigin(const Piece& piece, int index)
{
    const auto cell = blockcascade::Block({piece.shape, piece.turn, {0, 0}}, index);
    return {piece.position.x + cell.x * BlockSize, piece.position.y + cell.y * BlockSize};
}

// The shade pattern is lighter along the top-left of a block, so falling pieces read as blocks.
inline int BlockShade(int x, int y)
{
    if (x == 0 || y == 0)
    {
        return Shades - 1;
    }
    if (x == BlockSize - 1 || y == BlockSize - 1)
    {
        return 0;
    }
    return 1 + (x * 3 + y * 5) % 2;
}

// Simulation advances in fixed ticks of TickSeconds.
class Board
{
public:
    static constexpr float TickSeconds = 1.0f / 60.0f;

    explicit Board(std::uint32_t seed) : mRandom(seed) { Reset(); }

    void Reset()
    {
        mField = {};
        mClearing.clear();
        mScore = mClears = 0;
        mChain = 0;
        mFlashTicks = 0;
        mNext = Draw();
        Spawn();
    }

    const Field& Cells() const { return mField; }
    // Grain indices that are flashing before removal.
    const std::vector<int>& Clearing() const { return mClearing; }
    Piece Active() const { return mPiece; }
    Piece Next() const { return mNext; }
    std::uint64_t Score() const { return mScore; }
    std::uint64_t Clears() const { return mClears; }
    std::uint64_t Level() const { return 1 + mClears / ClearsPerLevel; }
    int Chain() const { return mChain; }
    bool Finished() const { return mFinished; }

    // Grains per second.
    float FallSpeed() const
    {
        return std::min(60.0f, 18.0f * std::pow(1.12f, static_cast<float>(Level() - 1)));
    }

    // Places one grain directly; used to set up positions.
    void Set(int x, int y, Grain grain) { mField[Index(x, y)] = grain; }

    bool Move(int grains)
    {
        auto piece = mPiece;
        piece.position.x += grains;
        return TryPlace(piece);
    }

    bool Rotate(int direction)
    {
        if (mPiece.shape == blockcascade::Square)
        {
            return false;
        }
        auto piece = mPiece;
        piece.turn = (piece.turn + direction + 4) % 4;
        for (int offset : {0, -3, 3, -6, 6, -9, 9, -12, 12})
        {
            piece.position.x = mPiece.position.x + offset;
            if (TryPlace(piece))
            {
                return true;
            }
        }
        return false;
    }

    void Drop()
    {
        if (mFinished)
        {
            return;
        }
        while (StepDown())
        {
        }
        Lock();
    }

    void Tick(bool fast)
    {
        if (mFinished)
        {
            return;
        }
        if (!mClearing.empty())
        {
            if (--mFlashTicks == 0)
            {
                for (int index : mClearing)
                {
                    mField[index] = 0;
                }
                mClearing.clear();
            }
            return;
        }

        for (int i = 0; i < SandStepsPerTick; ++i)
        {
            StepSand();
        }
        FindClears();
        if (!mClearing.empty())
        {
            return;
        }

        mFall += (fast ? FastFallSpeed : FallSpeed()) * TickSeconds;
        while (mFall >= 1.0f)
        {
            mFall -= 1.0f;
            if (!StepDown())
            {
                Lock();
                break;
            }
        }
    }

private:
    static constexpr int SandStepsPerTick = 2;
    static constexpr int FlashTicks = 24;
    static constexpr float FastFallSpeed = 90.0f;
    static constexpr std::uint64_t ClearsPerLevel = 5;

    static int Index(int x, int y) { return y * Width + x; }

    bool Fits(const Piece& piece) const
    {
        for (int block = 0; block < BlocksPerPiece; ++block)
        {
            const auto [left, top] = BlockOrigin(piece, block);
            if (left < 0 || left + BlockSize > Width || top < 0 || top + BlockSize > Height)
            {
                return false;
            }
            for (int y = top; y < top + BlockSize; ++y)
            {
                for (int x = left; x < left + BlockSize; ++x)
                {
                    if (mField[Index(x, y)] != 0)
                    {
                        return false;
                    }
                }
            }
        }
        return true;
    }

    bool TryPlace(const Piece& piece)
    {
        if (mFinished || !Fits(piece))
        {
            return false;
        }
        mPiece = piece;
        return true;
    }

    bool StepDown()
    {
        auto piece = mPiece;
        ++piece.position.y;
        return TryPlace(piece);
    }

    Piece Draw()
    {
        std::uniform_int_distribution<int> shape(0, static_cast<int>(Shapes.size()) - 1);
        std::uniform_int_distribution<int> color(0, Colors - 1);
        const int nextShape = shape(mRandom);
        return {nextShape, color(mRandom), 0, {Width / 2, BlockSize}};
    }

    void Spawn()
    {
        mPiece = mNext;
        mNext = Draw();
        mFall = 0.0f;
        mFinished = !Fits(mPiece);
    }

    void Lock()
    {
        for (int block = 0; block < BlocksPerPiece; ++block)
        {
            const auto [left, top] = BlockOrigin(mPiece, block);
            for (int y = 0; y < BlockSize; ++y)
            {
                for (int x = 0; x < BlockSize; ++x)
                {
                    mField[Index(left + x, top + y)] = MakeGrain(mPiece.color, BlockShade(x, y));
                }
            }
        }
        mChain = 0;
        Spawn();
    }

    void StepSand()
    {
        // Bottom-up, so each grain moves at most once. Alternating the scan avoids a lean.
        mScanLeft = !mScanLeft;
        for (int y = Height - 2; y >= 0; --y)
        {
            for (int i = 0; i < Width; ++i)
            {
                const int x = mScanLeft ? i : Width - 1 - i;
                const int from = Index(x, y);
                if (mField[from] == 0)
                {
                    continue;
                }
                if (mField[from + Width] == 0)
                {
                    std::swap(mField[from], mField[from + Width]);
                    continue;
                }
                const int side = (mRandom() & 1u) != 0 ? 1 : -1;
                for (int dx : {side, -side})
                {
                    if (x + dx >= 0 && x + dx < Width && mField[from + Width + dx] == 0)
                    {
                        std::swap(mField[from], mField[from + Width + dx]);
                        break;
                    }
                }
            }
        }
    }

    // A color clears when grains touching edge-to-edge or corner-to-corner join both walls.
    void FindClears()
    {
        std::array<bool, Width * Height> visited{};
        std::vector<int> group;
        int groups = 0;
        for (int row = 0; row < Height; ++row)
        {
            const int start = Index(0, row);
            if (mField[start] == 0 || visited[start])
            {
                continue;
            }
            const int color = ColorOf(mField[start]);
            bool spans = false;
            group.assign(1, start);
            visited[start] = true;
            for (std::size_t head = 0; head < group.size(); ++head)
            {
                const int x = group[head] % Width;
                const int y = group[head] / Width;
                spans = spans || x == Width - 1;
                for (int ny = std::max(0, y - 1); ny <= std::min(Height - 1, y + 1); ++ny)
                {
                    for (int nx = std::max(0, x - 1); nx <= std::min(Width - 1, x + 1); ++nx)
                    {
                        const int next = Index(nx, ny);
                        if (!visited[next] && mField[next] != 0 && ColorOf(mField[next]) == color)
                        {
                            visited[next] = true;
                            group.push_back(next);
                        }
                    }
                }
            }
            if (spans)
            {
                mClearing.insert(mClearing.end(), group.begin(), group.end());
                ++groups;
            }
        }

        if (groups > 0)
        {
            mChain += groups;
            mClears += groups;
            mScore += mClearing.size() * static_cast<std::uint64_t>(mChain);
            mFlashTicks = FlashTicks;
        }
    }

    std::mt19937 mRandom;
    Field mField{};
    std::vector<int> mClearing;
    Piece mPiece{};
    Piece mNext{};
    std::uint64_t mScore = 0;
    std::uint64_t mClears = 0;
    int mChain = 0;
    int mFlashTicks = 0;
    float mFall = 0.0f;
    bool mScanLeft = false;
    bool mFinished = false;
};

} // namespace sandcascade
