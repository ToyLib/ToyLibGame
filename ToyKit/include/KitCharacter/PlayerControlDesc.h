#pragma once

namespace toy::kit::character {

struct PlayerMotions
{
    int idle = 0;
    int run = 0;
    int jump = 0;
    int lockOnMove = 0;
    int attack = 0;
    int hitReact = 0;
    int death = 0;
};

struct PlayerMotionBinding
{
    const char* key;
    const char* label;
    int PlayerMotions::* member;
    bool once = false;
    const char* alias = nullptr;
};

inline constexpr PlayerMotionBinding PlayerMotionBindings[] = {
    {"idle", "Idle", &PlayerMotions::idle, false, "Stand"},
    {"run", "Run", &PlayerMotions::run, false, "Walk"},
    {"jump", "Jump", &PlayerMotions::jump, true},
    {"lockOnMove", "Lock-on move", &PlayerMotions::lockOnMove, false, "WalkSS"},
    {"attack", "Attack", &PlayerMotions::attack, true, "Slash"},
    {"hitReact", "Hit reaction", &PlayerMotions::hitReact, true, "Hit1"},
    {"death", "Death", &PlayerMotions::death, true, "Dead"},
};

struct PlayerControlDesc
{
    PlayerMotions motions;
    bool lockOn = true;
    float breakDistance = 35.0f;
    float lostGraceSec = 0.7f;
    bool orbitWallCollision = true;
    bool followWallCollision = false;
};

} // namespace toy::kit::character
