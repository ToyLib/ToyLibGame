#pragma once
#include <algorithm>
#include <cmath>

namespace game_entry::StarRelayRaw {

struct Round
{
    enum class State { Ready, Playing, Clear, Timeout };
    State state = State::Ready;
    double elapsed = 0;
    int penalty = 0;
    float cooldown = 0, pulse = 0, protection = 0;
    static constexpr int StarCount = 8;
    int collected = 0;

    bool CanDeliver(bool nearMaster) const
    {
        return state == State::Playing && collected == StarCount && nearMaster;
    }

    double Score() const { return elapsed + penalty; }
    double Remaining() const { return std::max(0., 25. - Score()); }
    bool Finished() const { return state == State::Clear || state == State::Timeout; }
    void Start() { if (state == State::Ready) state = State::Playing; }

    bool Activate()
    {
        if (Finished() || cooldown > 0) return false;
        Start();
        cooldown = 5;
        pulse = 1.5f;
        return true;
    }

    void Tick(float dt)
    {
        if (state != State::Playing) return;
        elapsed += dt;
        cooldown = std::max(0.f, cooldown - dt);
        pulse = std::max(0.f, pulse - dt);
        protection = std::max(0.f, protection - dt);
        if (Remaining() == 0) state = State::Timeout;
    }

    bool Hit()
    {
        if (state != State::Playing || pulse > 0 || protection > 0) return false;
        penalty += 3;
        protection = 1.3f;
        if (Remaining() == 0) state = State::Timeout;
        return true;
    }
};
}
