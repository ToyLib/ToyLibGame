#pragma once

#include "ToyGen/Canvas2D.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace ouroboros {

// Scene 2: a dotted snake closes into a ring, and a Langton's ant started inside it fills the grid.
class GridSnake
{
public:
    static constexpr double Seconds = 30.0;

    void Init(toy::Application& app);
    // t is seconds since the scene began. Any t may be passed; the ant is replayed as needed.
    void Update(double t);
    void Hide();

private:
    static constexpr int Columns = 96;
    static constexpr int Rows = 54;

    void ResetAnt();
    void StepAnt();
    void DrawSnake(double t);

    struct Cell { int column; int row; };

    std::optional<toygen::CellGrid2D> mGrid;
    std::optional<toygen::Rectangle> mFade;
    std::vector<Cell> mRing;          // closed path, in travel order
    std::vector<std::uint8_t> mAnt;   // 1 where the ant has flipped a cell
    std::vector<Cell> mDrawn;         // snake cells painted last frame
    int mAntColumn = 0, mAntRow = 0, mAntDirection = 0;
    long mAntSteps = 0;
    bool mVisible = true;
};

} // namespace ouroboros
