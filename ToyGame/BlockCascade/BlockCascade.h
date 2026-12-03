#pragma once

#include "Board.h"
#include "ToyGen/Canvas2D.h"

#include <optional>
#include <vector>

namespace blockcascade {

class Game final : public toygen::App
{
protected:
    const char* GetGameWindowTitle() const override { return "Block Cascade"; }
    void InitGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float seconds) override;

private:
    void Refresh();

    Board mBoard{std::random_device{}()};
    std::vector<toygen::Rectangle> mCells;
    std::vector<toygen::Rectangle> mPreview;
    std::optional<toygen::HudText> mStats;
    std::optional<toygen::HudText> mState;
    toygen::KeyRepeat mLeft;
    toygen::KeyRepeat mRight;
    toygen::KeyRepeat mDown;
    float mFrameSeconds = 0.0f;
    float mGravity = 0.0f;
    bool mPaused = false;
};

} // namespace blockcascade
