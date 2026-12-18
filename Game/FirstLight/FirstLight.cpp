#include "Entry.h"
#include "Asset/Material/Texture.h"
#include "Graphics/Sprite/SpriteComponent.h"
#include "Input/InputSystem.h"
#include <stdexcept>

namespace firstlight {
namespace {
constexpr toygen::OrbitView DefaultView{
    .yaw=.25f, .pitch=.82f, .distance=10.f, .minDistance=3.f, .maxDistance=25.f
};
constexpr float Rates[] = {.25f,1.f,2.f};
constexpr const char* Speeds[] = {"0.25x","1x","2x"};
}

void Game::InitGame()
{
    SetSceneStyle({});
    camera=AddOrbitCamera(DefaultView);
    restart();
    frame=std::make_shared<toy::Texture>();
    draw();
    auto* screen=AddObject().CreateComponent<toy::SpriteComponent>(10);
    screen->SetTexture(frame);
    title=AddHudText(Vector2{32,28},"FIRST LIGHT",Vector3{.93f,.94f,1.f},25);
    phase=AddHudText(Vector2{33,64},"",Vector3{.48f,.79f,1.f},15);
    telemetry=AddHudText(Vector2{33,90},"",Vector3{.66f,.70f,.79f},13);
    controls=AddHudText(Vector2{32,675},"",Vector3{.68f,.74f,.85f},14);
    updateHud();
}

void Game::restart()
{
    cosmos.reset(seed);
    stepper.Reset();
    camera->SetView(DefaultView);
    autoOrbit=true;
    paused=false;
    dirty=true;
}

void Game::ProcessInput(const toy::InputState& input)
{
    if(Pressed(input,SDL_SCANCODE_SPACE)) paused=!paused;
    if(Pressed(input,SDL_SCANCODE_R)) restart();
    if(Pressed(input,SDL_SCANCODE_N)) { ++seed; restart(); }
    if(Pressed(input,SDL_SCANCODE_H)) showHud=!showHud;
    if(Pressed(input,SDL_SCANCODE_W)) { arms=!arms; dirty=true; }
    if(Pressed(input,SDL_SCANCODE_1)) speed=0;
    if(Pressed(input,SDL_SCANCODE_2)) speed=1;
    if(Pressed(input,SDL_SCANCODE_3)) speed=2;
    if(Pressed(input,SDL_SCANCODE_C))
    {
        camera->SetView(DefaultView);
        autoOrbit=true;
        dirty=true;
    }
    const auto before=camera->View();
    camera->Navigate(input);
    const auto after=camera->View();
    const bool rotated=after.yaw!=before.yaw || after.pitch!=before.pitch;
    if(rotated) autoOrbit=false;
    if(rotated || after.distance!=before.distance) dirty=true;
}

void Game::UpdateGame(float deltaTime)
{
    const unsigned steps=paused ? 0 : stepper.Advance(deltaTime*Rates[speed]);
    for(unsigned i=0;i<steps;++i) cosmos.advance();
    if(steps && autoOrbit)
    {
        auto view=camera->View();
        view.yaw+=.023f*steps*Cosmos::Step;
        camera->SetView(view);
    }
    if(steps || dirty) draw();
    updateHud();
}

void Game::draw()
{
    camera->Aim(Vector3::Zero);
    const auto view=camera->View();
    const auto* pixels=light.render(cosmos,view.yaw,view.pitch,10.f/view.distance,arms);
    if(!frame->LoadFromMemory(pixels,Starlight::W,Starlight::H))
        throw std::runtime_error("First Light: texture upload failed");
    dirty=false;
}

void Game::updateHud()
{
    const float t=cosmos.time();
    const char* stage=t<Cosmos::Expansion ? "01   EXPANSION" :
                      t<10 ? "02   GRAVITATIONAL COLLAPSE" :
                      !cosmos.clouds.empty() ? "03   CLOUD MERGERS" :
                      t<22 ? "04   DISK FORMATION" : "05   ROTATING GALAXY";
    title->SetText(showHud ? "FIRST LIGHT" : "");
    phase->SetText(showHud ? stage : "");
    std::string status=paused ? "PAUSED" : Speeds[speed];
    status+="   /   T +"+std::to_string(int(t))+"   /   "+std::to_string(cosmos.clouds.size())+" CLOUDS";
    if(!arms) status+="   /   MASS ONLY";
    telemetry->SetText(showHud ? status : "");
    controls->SetText(showHud ?
        "SPACE Pause    1 2 3 Speed    R Replay    N New seed    Drag Orbit    Wheel Zoom    C Reset view    W Arms    H Hide" : "");
}
} // namespace firstlight
