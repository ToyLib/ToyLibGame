#pragma once

#include "Board.h"
#include "ToyGen/Canvas2D.h"

#include <optional>
#include <vector>

namespace sandcascade {

class Game final : public toygen::App
{
protected:
    const char* GetGameWindowTitle() const override { return "Sand Cascade"; }
    void InitGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float seconds) override;

private:
    void Restart();
    void Refresh();

    Board mBoard{std::random_device{}()};
    std::vector<toygen::Rectangle> mGrains;
    Field mShown{}; // what each rectangle currently displays
    std::vector<toygen::Rectangle> mPreview;
    std::optional<toygen::HudText> mStats;
    std::optional<toygen::HudText> mState;
    toygen::FixedStepper mStepper{Board::TickSeconds, 6};
    toygen::KeyRepeat mLeft;
    toygen::KeyRepeat mRight;
    float mFrameSeconds = 0.0f;
    unsigned mFrame = 0;
    bool mFast = false;
    bool mPaused = false;
};

} // namespace sandcascade
