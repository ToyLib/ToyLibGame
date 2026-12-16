#include "Entry.h"
#include "ToyKit.h"
#include "ToyLib.h"
#include "Camera/FixedCameraComponent.h"
#include "Graphics/Mesh/UnlitMeshComponent.h"
#include <vector>
#include <cmath>
#include <stdexcept>

namespace game_entry::StarRelay
{
namespace
{
using namespace toy::kit;

const Vector3 Gold(1.f, .83f, .16f);
const Vector3 Mint(.24f, 1.f, .84f);
const Vector3 Pink(1.f, .32f, .65f);
constexpr float TimeLimit = 25.f;

// カメラに向いた星とトゲ。中心から交互に色を変えて稜線を出す。
void MakeToken(toy::Actor& actor, bool hazard)
{
    const int tips = hazard ? 9 : 5;
    auto vertex = [=](int i) {
        const float angle = i * Math::Pi / tips;
        const float radius = i % 2 ? (hazard ? .63f : .4f) : 1.f;
        const float up = radius * std::cos(angle);
        return Vector3(radius * std::sin(angle), .6f * up, .8f * up);
    };
    for (int side = 0; side < 2; ++side)
    {
        std::vector<Vector3> points;
        for (int i = side; i < 2 * tips; i += 2)
            points.insert(points.end(), {Vector3::Zero, vertex(i), vertex(i + 1)});
        auto* mesh = actor.CreateComponent<toy::UnlitMeshComponent>();
        mesh->SetStyle({.color = hazard ? (side ? Pink : Vector3(.42f, .04f, .55f))
                                       : (side ? Gold : Vector3(1.f, .47f, .03f))});
        mesh->SetTriangles(points);
    }
}

bool Near(Vector3 a, Vector3 b, float radius)
{
    const auto d = a - b;
    return d.x * d.x + d.z * d.z <= radius * radius;
}

struct Relay : IScene
{
    struct Star
    {
        float x, z;
        toy::Actor* actor = nullptr;
    };
    const char* GetSceneID() const override { return "Run"; }

    struct Patrol
    {
        toy::Actor* actor;
        Vector3 start, end;
        float speed, phase;
    };
    std::vector<Star> stars;
    std::vector<Patrol> spikes;
    Character* hero = nullptr;
    ResourcePool charge{5};
    HudGauge* gauge = nullptr;
    toy::TextSpriteComponent* score = nullptr;
    toy::TextSpriteComponent* goal = nullptr;
    toy::ChoiceListActor* retry = nullptr;
    size_t collected = 0;
    float elapsed = 0;
    float penalty = 0;
    float protection = 0;
    float pulse = 0;
    bool running = false;
    bool finished = false;

    Vector3 Ground(float x, float z, float height)
    {
        toy::GroundHit hit;
        if (GetApp()->GetPhysWorld()->GetGroundHitAt(Vector3(x, 100, z), hit))
            height += hit.y;
        return Vector3(x, height, z);
    }

    void OnLayoutLoaded() override
    {
        for (const auto& marker : GetSceneDesc()->markers)
        {
            if (marker.id.starts_with("Star"))
                stars.push_back({marker.position.x, marker.position.z});
        }
        SetPlayArea(PlayArea{Vector3(-16, 0, -9), Vector3(16, 0, 9)});
        CreatePlayAreaBoundary(Mint);
        for (auto& star : stars)
        {
            star.actor = CreateActor<toy::Actor>();
            MakeToken(*star.actor, false);
            star.actor->SetPosition(Ground(star.x, star.z, 1));
        }
        auto patrol = [this](const std::string& id, float speed, float phase) {
            const auto* a = FindMarker(id + "A");
            const auto* b = FindMarker(id + "B");
            if (!a || !b) return;
            auto* actor = CreateActor<toy::Actor>();
            MakeToken(*actor, true);
            spikes.push_back({actor, a->position, b->position, speed, phase});
        };
        patrol("Spike1", 1.2f, 0);
        patrol("Spike2", 1.5f, Math::Pi / 2);
        patrol("Spike3", 1.f, 0);
        MoveSpikes();
    }

    void MoveSpikes()
    {
        for (const auto& spike : spikes)
        {
            const float t = .5f + .5f * std::sin(spike.speed * elapsed + spike.phase);
            const auto p = spike.start + (spike.end - spike.start) * t;
            spike.actor->SetPosition(Ground(p.x, p.z, 1));
        }
    }

    void SpawnCharacters() override
    {
        auto toby = character::LoadCharacter(*GetApp(), StudioPaths::Character("Toby"));
        if (!toby) throw std::runtime_error("Star Relay requires Toby");
        hero = SetPlayer(character::CreatePlayer(*toby, GetApp(), Vector3::Zero));
        ConstrainToPlayArea(*hero);
        auto create = character::MakeNPCFactory(StudioPaths::Character("Master"));
        RegisterNPC("Master", [this, create](toy::Application* app, const Vector3& pos, Prefab* player) {
            auto npc = create(app, pos, player);
            if (npc)
            {
                RegisterInteraction(npc->GetBody(), {
                    .radius = 3.5f, .prompt = "Z / A   師匠に星を渡す",
                    .available = [this] { return !finished && collected == stars.size(); },
                    .onInteract = [this] { Finish(true); }
                });
            }
            return npc;
        });

        auto* camera = CreateActor<toy::Actor>()->CreateComponent<toy::FixedCameraComponent>();
        const auto center = Ground(0, 0, 0);
        camera->LookAt(center + Vector3(0, 26, -19), center);
        GetApp()->GetCameraManager()->SetActiveCamera(camera);
        UpdatePlayAreaBoundary(center);
    }

    void DefineUI() override
    {
        auto& owner = *CreateActor<toy::Actor>();
        auto font = GetApp()->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 22);
        const Vector3 navy(.035f, .055f, .14f);
        CreateHudPanel(owner, Hud(), "Header", {Vector2(0, 0), Vector2(1280, 68)}, navy, .92f);
        CreateHudPanel(owner, Hud(), "Footer", {Vector2(0, 650), Vector2(1280, 70)}, navy, .92f);
        score = CreateHudText(owner, Hud(), "Score", {Vector2(28, 18), Vector2(470, 34)}, font);
        score->SetColor(Gold);
        goal = CreateHudText(owner, Hud(), "Goal", {Vector2(500, 18), Vector2(455, 34)}, font);
        gauge = owner.CreateComponent<HudGauge>(Hud(), "Pulse", HudGaugeDesc{
            .fallback = {Vector2(968, 18), Vector2(285, 32)}, .font = font, .label = "磁石", .color = Mint});
        auto* keys = CreateHudText(owner, Hud(), "Controls", {Vector2(28, 669), Vector2(1220, 34)}, font);
        keys->SetText("矢印 / 左スティック  移動     V / Y  磁石＋無敵     Z / A  ジャンプ・渡す     Enter / Start  ポーズ     トゲに触れると －3秒");
        CreateInteractionHint("Deliver", {Vector2(515, 570), Vector2(360, 40)}, font);
        toy::ChoiceListActor::Desc menu;
        menu.font = font;
        menu.pauseGame = true;
        menu.allowCancel = false;
        retry = CreateActor<toy::ChoiceListActor>(menu);
        RefreshHud();
    }

    void ProcessInput(const toy::InputState& input) override
    {
        if (finished) return;
        IScene::ProcessInput(input);
        if (!finished && input.IsButtonPressed(toy::GameButton::Y) && charge.TryConsume(charge.Max()))
        {
            running = true;
            pulse = 1.5f;
            GetApp()->GetSoundMixer()->PlaySoundEffect2D(StudioPaths::SEPath("FireCast.wav"), .5f);
        }
    }

    float Remaining() const { return std::max(0.f, TimeLimit - elapsed - penalty); }

    void RefreshHud()
    {
        score->SetFormat("STAR RELAY     星  {} / {}     残り  {:02} 秒", collected, stars.size(),
                         static_cast<int>(std::ceil(Remaining())));
        gauge->SetValue(static_cast<int>(charge.Value() * 20), 100);
        goal->SetColor(protection > 0 ? Pink : Mint);
        if (!running) goal->SetText("移動でスタート！　金色の星を集めよう");
        else if (protection > 0) goal->SetText("トゲに接触！　－3 秒");
        else if (collected == stars.size()) goal->SetText("師匠に届けよう！　Z / A");
        else if (pulse > 0) goal->SetText("磁石発動中！　トゲも無効");
        else goal->SetText("星を全部集めて師匠へ");
    }

    void Update(float dt) override
    {
        if (finished) return;
        running = running || hero->IsMoving();
        if (!running) return;
        elapsed += dt;
        charge.Restore(dt);
        pulse = std::max(0.f, pulse - dt);
        protection = std::max(0.f, protection - dt);
        MoveSpikes();
        const auto pos = hero->GetPosition();
        UpdatePlayAreaBoundary(pos);
        for (const auto& spike : spikes)
        {
            if (pulse > 0 || protection > 0 || !Near(pos, spike.actor->GetPosition(), 1.45f)) continue;
            penalty += 3;
            protection = 1.3f;
            GetApp()->GetSoundMixer()->PlaySoundEffect2D(StudioPaths::SEPath("Hit.wav"), .6f);
        }
        if (Remaining() <= 0) return Finish(false);
        for (auto& star : stars)
        {
            if (!star.actor) continue;
            auto p = star.actor->GetPosition();
            if (pulse > 0 && Near(pos, p, 6))
                p += (pos - p) * std::min(1.f, 10 * dt);
            p.y = Ground(p.x, p.z, 1.f + .2f * std::sin(elapsed * 4 + star.x)).y;
            star.actor->SetPosition(p);
            if (!Near(pos, p, 1.5f)) continue;
            star.actor->DestroyActor();
            star.actor = nullptr;
            ++collected;
            GetApp()->GetSoundMixer()->PlaySoundEffect2D(StudioPaths::SEPath("Cast.wav"), .4f);
        }
        RefreshHud();
    }

    void Finish(bool won)
    {
        finished = true;
        RefreshHud();
        goal->SetColor(won ? Mint : Pink);
        if (won) goal->SetFormat("お届け成功！　記録  {:.2f} 秒", elapsed + penalty);
        else goal->SetText("時間切れ！　もう一度挑戦しよう");
        retry->Open({"再挑戦   Z / A"}, [this](int) { RequestChange("Run"); });
    }
};
}

Application::Application()
{
    StudioPaths::MountProject(*GetAssetManager(), "Game/StarRelay");
}

void Application::InitGame()
{
    flow = std::make_unique<GameFlow>(this);
    flow->RegisterScene<Relay>("Run");
    PauseMenuDesc pause;
    pause.list.font = GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 22);
    pause.items = {{"やり直す", [this] { flow->RequestChange("Run"); }}};
    flow->EnablePauseMenu(pause);
    flow->SetInitialScene("Run");
}

void Application::ProcessInput(const toy::InputState& input) { flow->ProcessInput(input); }
void Application::UpdateGame(float dt) { flow->Update(dt); }
void Application::ShutdownGame()
{
    if (flow) flow->Shutdown();
    flow.reset();
}
}
