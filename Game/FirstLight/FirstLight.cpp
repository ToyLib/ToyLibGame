#include "Entry.h"
#include "Asset/Material/Texture.h"
#include "Graphics/Sprite/SpriteComponent.h"
#include "Input/InputSystem.h"
#include "Render/IRenderer.h"
#include <stdexcept>

namespace firstlight {
namespace {
constexpr toygen::OrbitView DefaultView{
    .yaw=.25f, .pitch=.82f, .distance=10.f, .minDistance=3.f, .maxDistance=25.f
};
std::string formatCount(size_t value)
{
    auto text=std::to_string(value);
    for(size_t i=text.size();i>3;i-=3) text.insert(i-3,",");
    return text;
}

constexpr float Rates[] = {.25f,1.f,2.f};
constexpr const char* Speeds[] = {"0.25x","1x","2x"};
}

void Game::InitGame()
{
    camera=AddOrbitCamera(DefaultView);
    frame=std::make_shared<toy::Texture>();
    screen=AddObject().CreateComponent<toy::SpriteComponent>(10);
    screen->SetVisible(false);
    if (auto kernel=AddComputeProgram("Galaxy.comp",4,sizeof(GpuCosmos::Params)))
    {
        gpu.emplace(*kernel);
        gpuEnabled=true;
    }
    else
    {
        cloud=AddPointCloud(Cosmos::Count);
        points.reserve(Cosmos::Count);
        haze=AddPointCloud(Cosmos::Count/4);
        glow.reserve(Cosmos::Count/4);
    }
    restart();
    draw();
    title=AddHudText(Vector2{32,28},"FIRST LIGHT",Vector3{.93f,.94f,1.f},25);
    phase=AddHudText(Vector2{33,64},"",Vector3{.48f,.79f,1.f},15);
    telemetry=AddHudText(Vector2{33,90},"",Vector3{.66f,.70f,.79f},13);
    particles=AddHudText(Vector2{33,111},"",Vector3{.66f,.70f,.79f},13);
    controls=AddHudText(Vector2{32,675},"",Vector3{.68f,.74f,.85f},14);
    updateHud();
}

void Game::restart()
{
    visibleStars=std::make_shared<uint32_t>(UINT32_MAX);
    cosmos.reset(seed);
    if(simulatingOnGpu()) gpu->upload(cosmos);
    stepper.Reset();
    camera->SetView(DefaultView);
    autoOrbit=true;
    paused=false;
    dirty=true;
}

void Game::setMode(bool gpuDraw, bool gpuMode)
{
    if(gpuRendering!=gpuDraw) visibleStars=std::make_shared<uint32_t>(UINT32_MAX);
    const bool wasGpu=simulatingOnGpu();
    gpuRendering=gpuDraw;
    gpuEnabled=gpuMode && gpu.has_value();
    if(wasGpu && !simulatingOnGpu()) gpu->download(cosmos);
    if(!wasGpu && simulatingOnGpu()) gpu->upload(cosmos);
    dirty=true;
}

void Game::ProcessInput(const toy::InputState& input)
{
    if(Pressed(input,SDL_SCANCODE_SPACE)) paused=!paused;
    if(Pressed(input,SDL_SCANCODE_R)) restart();
    if(Pressed(input,SDL_SCANCODE_N)) { ++seed; restart(); }
    if(Pressed(input,SDL_SCANCODE_H)) showHud=!showHud;
    if(Pressed(input,SDL_SCANCODE_P)) setMode(!gpuRendering,gpuEnabled);
    if(gpu && Pressed(input,SDL_SCANCODE_G)) setMode(true,!simulatingOnGpu());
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
    for(unsigned i=0;i<steps;++i)
    {
        if(simulatingOnGpu()) gpu->advance(cosmos);
        else cosmos.advance();
    }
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
    const bool drawPoints=gpuRendering && !gpu;
    if(dirty)
    {
        if(cloud) cloud->SetVisible(drawPoints);
        if(haze) haze->SetVisible(drawPoints);
        screen->SetVisible(!drawPoints);
        SetSceneStyle({.background=Vector3{.012f,.017f,.045f}, .bloom=drawPoints ? .55f : 0.f});
    }
    if(gpuRendering && gpu)
    {
        if(!frame->GetGPU())
        {
            std::vector<uint32_t> blank(Starlight::W*Starlight::H);
            if(!frame->LoadFromMemory(blank.data(),Starlight::W,Starlight::H))
                throw std::runtime_error("First Light: cannot create GPU image");
        }
        gpu->render(cosmos,arms,view,!simulatingOnGpu());
        gpu->sampleVisible(visibleStars);
        gpu->present(frame);
        screen->SetTexture(frame);
    }
    else if(drawPoints)
    {
        points.clear();
        glow.clear();
        // Match the reference framing at the default orbit distance.
        const float worldPerPixel=2.f*DefaultView.distance*
            std::tan(Math::ToRadians(GetRenderer()->GetPerspectiveFov())*.5f)/Starlight::H;
        const float pixelScale=GetRenderer()->GetScreenHeight()/Starlight::H;
        *visibleStars=0;
        const Vector3 direction{std::sin(view.yaw)*std::cos(view.pitch),std::sin(view.pitch),
                                std::cos(view.yaw)*std::cos(view.pitch)};
        const auto up=std::abs(direction.y)>.99f ? Vector3::UnitX : Vector3::UnitY;
        const auto vp=Matrix4::CreateLookAt(direction*view.distance,Vector3::Zero,up)*
                      GetRenderer()->GetProjectionMatrix();
        Starlight::emitStars(cosmos,arms,[&](const Star& star,float scale,auto c,float k,float heat) {
            const Vec p=star.p;
            const Vector3 pos=Vector3{-p.x,-p.z,-p.y}*(scale*worldPerPixel);
            const auto ndc=Vector3::TransformWithPerspDiv(pos,vp);
            if(std::abs(ndc.x)<=1 && std::abs(ndc.y)<=1 && std::abs(ndc.z)<=1 &&
               Vector3::Dot(pos,direction)<view.distance) ++*visibleStars;
            const float size=star.brightness>5 ? 10.f : 4.5f;
            const float intensity=.64f*k/(1.f+.28f*k);
            const Vector3 color{c.red,c.green,c.blue};
            points.push_back({pos,size*pixelScale,color*intensity,1.f});
            // Sample one in four stars for the diffuse layer to limit overdraw.
            if(points.size()%4==0)
                glow.push_back({pos,38.f*pixelScale,color,k*(.046f-.034f*heat)});
        });
        cloud->SetPoints(points);
        haze->SetPoints(glow);
    }
    else
    {
        if(!light) light=std::make_unique<Starlight>();
        const auto* pixels=light->render(cosmos,view.yaw,view.pitch,10.f/view.distance,arms);
        *visibleStars=light->visibleStars;
        if(!frame->LoadFromMemory(pixels,Starlight::W,Starlight::H))
            throw std::runtime_error("First Light: texture upload failed");
        screen->SetTexture(frame);
    }
    dirty=false;
}

void Game::updateHud()
{
    const float t=cosmos.time();
    const char* stage=t<Cosmos::Expansion ? "01   EXPANSION" :
                      t<10 ? "02   GRAVITATIONAL COLLAPSE" :
                      (simulatingOnGpu() ? t<18 : !cosmos.clouds.empty()) ? "03   CLOUD MERGERS" :
                      t<22 ? "04   DISK FORMATION" : "05   ROTATING GALAXY";
    title->SetText(showHud ? "FIRST LIGHT" : "");
    phase->SetText(showHud ? stage : "");
    std::string status=paused ? "PAUSED" : Speeds[speed];
    status+="   /   T +"+std::to_string(int(t));
    if(simulatingOnGpu()) status+="   /   VK COMPUTE";
    else status+="   /   "+std::to_string(cosmos.clouds.size())+" CLOUDS"+
                 (gpuRendering ? (gpu ? "   /   CPU + GPU IMAGE" : "   /   CPU + POINT CLOUD") : "   /   CPU IMAGE");
    if(!arms) status+="   /   MASS ONLY";
    telemetry->SetText(showHud ? status : "");
    const auto visible=*visibleStars==UINT32_MAX ? "--" : formatCount(*visibleStars);
    particles->SetText(showHud ? "STARS   "+visible+" VISIBLE   /   "+
                       formatCount(cosmos.stars.size())+" SIMULATED" : "");
    controls->SetText(showHud ?
        std::string("SPACE Pause   1 2 3 Speed   R Replay   N Seed   Drag Orbit   Wheel Zoom   C View   W Arms   P Image")+
        (gpu ? "   G Compute" : "")+"   H Hide" : "");
}
} // namespace firstlight
