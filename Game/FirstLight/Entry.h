#pragma once
#include "ToyGen/ToyGen.h"
#include "Starlight.h"

namespace firstlight {

class Game final : public toygen::App
{
protected:
    const char* GetGameWindowTitle() const override { return "First Light  /  Galaxy Formation"; }
    void InitGame() override;
    void ShutdownGame() override { frame.reset(); }
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float deltaTime) override;

private:
    void restart();
    void draw();
    void updateHud();
    Cosmos cosmos;
    std::unique_ptr<Starlight> light;
    std::optional<toygen::PointCloud> cloud, haze;
    std::vector<toygen::Point> points, glow;
    toy::SpriteComponent* screen{};
    bool usePoints=true;
    toygen::FixedStepper stepper{Cosmos::Step, 5};
    std::optional<toygen::OrbitCamera> camera;
    std::optional<toygen::HudText> title, phase, telemetry, controls;
    std::shared_ptr<toy::Texture> frame;
    unsigned seed=42;
    int speed=1;
    bool paused=false, autoOrbit=true, showHud=true, arms=true, dirty=true;
};

} // namespace firstlight

namespace game_entry::FirstLight {
using Application = firstlight::Game;
inline constexpr char DisplayName[] = "First Light";
inline constexpr int ListPriority = 10;
inline constexpr int VirtualWidth = firstlight::Starlight::W;
inline constexpr int VirtualHeight = firstlight::Starlight::H;
}
