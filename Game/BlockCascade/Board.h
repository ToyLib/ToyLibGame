#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <random>

namespace blockcascade {

struct Cell
{
    int x;
    int y;
};

using Shape = std::array<Cell, 4>;

enum ShapeIndex { Straight, Square, Tee, Jay, Ell, Ess, Zee };

inline constexpr std::array Shapes{
    Shape{Cell{-1, 0}, {0, 0}, {1, 0}, {2, 0}},   // I
    Shape{Cell{0, -1}, {1, -1}, {0, 0}, {1, 0}},  // O
    Shape{Cell{0, -1}, {-1, 0}, {0, 0}, {1, 0}},  // T
    Shape{Cell{-1, -1}, {-1, 0}, {0, 0}, {1, 0}}, // J
    Shape{Cell{1, -1}, {-1, 0}, {0, 0}, {1, 0}},  // L
    Shape{Cell{0, -1}, {1, -1}, {-1, 0}, {0, 0}}, // S
    Shape{Cell{-1, -1}, {0, -1}, {0, 0}, {1, 0}}, // Z
};
inline constexpr int BlocksPerPiece = static_cast<int>(Shape{}.size());

struct Piece
{
    int shape;
    int turn;
    Cell position;
};

inline Cell Block(const Piece& piece, int index)
{
    auto cell = Shapes[piece.shape][index];
    if (piece.shape != Square)
    {
        // The straight piece pivots between cells, keeping both rotations in its spawn area.
        const int pivotOffset = piece.shape == Straight ? 1 : 0;
        for (int i = 0; i < piece.turn; ++i)
        {
            cell = {pivotOffset - cell.y, cell.x};
        }
    }
    return {cell.x + piece.position.x, cell.y + piece.position.y};
}

class Board
{
public:
    static constexpr int Width = 10;
    static constexpr int Height = 20;
    using Row = std::array<int, Width>;
    using Grid = std::array<Row, Height>;

    explicit Board(std::uint32_t seed) : mRandom(seed) { Reset(); }

    void Reset()
    {
        mGrid = {};
        mScore = mLines = 0;
        mUsed = Shapes.size();
        mNext = Draw();
        Spawn();
    }

    const Grid& Cells() const { return mGrid; }
    Piece Active() const { return mPiece; }
    int Next() const { return mNext; }
    std::uint64_t Lines() const { return mLines; }
    std::uint64_t Score() const { return mScore; }
    bool Finished() const { return mFinished; }

    bool Move(int direction)
    {
        auto piece = mPiece;
        piece.position.x += direction;
        return Place(piece);
    }

    bool Rotate(int direction)
    {
        auto piece = mPiece;
        piece.turn = (piece.turn + direction + 4) % 4;
        for (int offset : {0, -1, 1, -2, 2})
        {
            piece.position.x = mPiece.position.x + offset;
            if (Place(piece))
            {
                return true;
            }
        }
        return false;
    }

    Piece Landing() const
    {
        auto piece = mPiece;
        if (mFinished)
        {
            return piece;
        }
        auto next = piece;
        ++next.position.y;
        while (Fits(next))
        {
            piece = next;
            ++next.position.y;
        }
        return piece;
    }

    void Drop()
    {
        if (!mFinished)
        {
            mPiece = Landing();
            Lock();
        }
    }

    void Fall()
    {
        if (mFinished)
        {
            return;
        }
        auto next = mPiece;
        ++next.position.y;
        if (!Place(next))
        {
            Lock();
        }
    }

private:
    bool Fits(const Piece& piece) const
    {
        for (int index = 0; index < BlocksPerPiece; ++index)
        {
            const auto [x, y] = Block(piece, index);
            if (x < 0 || x >= Width || y < 0 || y >= Height || mGrid[y][x] != 0)
            {
                return false;
            }
        }
        return true;
    }

    bool Place(Piece piece)
    {
        if (mFinished || !Fits(piece))
        {
            return false;
        }
        mPiece = piece;
        return true;
    }

    int Draw()
    {
        if (mUsed == mBag.size())
        {
            for (std::size_t i = 0; i < mBag.size(); ++i)
            {
                mBag[i] = static_cast<int>(i);
            }
            std::shuffle(mBag.begin(), mBag.end(), mRandom);
            mUsed = 0;
        }
        return mBag[mUsed++];
    }

    void Spawn()
    {
        mPiece = {mNext, 0, {Width / 2, 1}};
        mNext = Draw();
        mFinished = !Fits(mPiece);
    }

    void Lock()
    {
        for (int index = 0; index < BlocksPerPiece; ++index)
        {
            const auto [x, y] = Block(mPiece, index);
            mGrid[y][x] = mPiece.shape + 1;
        }

        std::array<bool, Width> fullColumns;
        fullColumns.fill(true);
        for (const auto& row : mGrid)
        {
            for (int x = 0; x < Width; ++x)
            {
                fullColumns[x] = fullColumns[x] && row[x] != 0;
            }
        }

        Grid compacted{};
        int write = Height - 1;
        for (int y = Height - 1; y >= 0; --y)
        {
            const auto& row = mGrid[y];
            if (std::all_of(row.begin(), row.end(), [](int cell) { return cell != 0; }))
            {
                continue;
            }
            for (int x = 0; x < Width; ++x)
            {
                compacted[write][x] = fullColumns[x] ? 0 : row[x];
            }
            --write;
        }
        mGrid = compacted;
        const int cleared = Height - 1 - write +
            static_cast<int>(std::count(fullColumns.begin(), fullColumns.end(), true));
        mLines += cleared;
        mScore += 5 + 100 * cleared * cleared;
        Spawn();
    }

    std::mt19937 mRandom;
    Grid mGrid{};
    std::array<int, Shapes.size()> mBag{};
    std::size_t mUsed = Shapes.size();
    Piece mPiece{};
    int mNext = 0;
    std::uint64_t mLines = 0;
    std::uint64_t mScore = 0;
    bool mFinished = false;
};

} // namespace blockcascade
