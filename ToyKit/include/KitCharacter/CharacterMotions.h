#pragma once

namespace toy::kit::character {

// 既存の戦闘モデル用の既定値。プロジェクトのモデル定義で上書きできる。戦闘の数値を持たないキャラクターは idle と flee だけを使う。
struct CharacterMotions
{
    int idle = 3;
    int wander = 10;
    int returnHome = 10;
    int alert = 3;
    int flee = 9;
    int observe = 3;
    int chase = 9;
    int attack = 8;
    int retreat = 9;
    int combatObserve = 3;
    int strafe = 10;
    int hitReact = 2;
    int death = 0;
};

// CharacterData Designer、JSON、コード生成で同じ対応表を使う。key は JSON と C++ のメンバー名を兼ねる。
struct MotionBinding
{
    const char* key;
    const char* label;
    int CharacterMotions::* member;
    bool once = false;

    bool AppliesTo(bool hasCombat) const
    {
        return hasCombat || member == &CharacterMotions::idle || member == &CharacterMotions::flee;
    }
};

inline constexpr MotionBinding MotionBindings[] = {
    {"idle", "Idle", &CharacterMotions::idle},
    {"wander", "Wander", &CharacterMotions::wander},
    {"returnHome", "Return", &CharacterMotions::returnHome},
    {"alert", "Alert", &CharacterMotions::alert},
    {"flee", "Flee", &CharacterMotions::flee},
    {"observe", "Observe", &CharacterMotions::observe},
    {"chase", "Chase", &CharacterMotions::chase},
    {"attack", "Attack", &CharacterMotions::attack, true},
    {"retreat", "Retreat", &CharacterMotions::retreat},
    {"combatObserve", "Combat watch", &CharacterMotions::combatObserve},
    {"strafe", "Strafe", &CharacterMotions::strafe},
    {"hitReact", "Hit reaction", &CharacterMotions::hitReact, true},
    {"death", "Death", &CharacterMotions::death, true},
};

} // namespace toy::kit::character
