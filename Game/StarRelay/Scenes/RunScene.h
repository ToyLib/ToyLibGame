#pragma once

#include "ToyKit.h"
#include <vector>

namespace game_entry::StarRelay {

class RunScene final : public toy::kit::IScene
{
public:
    static constexpr auto SceneID = "Run";
    const char* GetSceneID() const override { return SceneID; }

private:
    struct Star
    {
        float x;
        toy::Actor* actor = nullptr;
    };
    struct Patrol
    {
        toy::Actor* actor;
        Vector3 start, end;
        float speed, phase;
    };
    std::vector<Star> stars;
    std::vector<Patrol> spikes;
    toy::kit::Character* hero = nullptr;
    toy::kit::Cooldown pulseCooldown, pulse, protection;
    size_t collected = 0;
    static constexpr float TimeLimit = 25.f;
    toy::kit::TimedRound round{TimeLimit};

    void ValidateLayout(const toy::kit::SceneDesc& scene, toy::kit::SceneDiagnostics& report) const override;
    void ValidateHud(const toy::kit::HudLayout& hud, toy::kit::SceneDiagnostics& report) const override;
    void OnLayoutLoaded() override;
    void MoveSpikes();
    bool CanDeliver() const { return round.Playing() && !stars.empty() && collected == stars.size(); }


    void SpawnCharacters() override;
    void DefineUI() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGoal(toy::TextSpriteComponent& goal) const;
    void Update(float dt) override;
    void UpdatePaused(float) override;
    void Finish();
};

} // namespace game_entry::StarRelay
