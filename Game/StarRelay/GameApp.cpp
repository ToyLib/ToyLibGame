#include "Entry.h"
#include "SceneChecks.h"
#include "ToyKit.h"
#include "ToyLib.h"
#include "Graphics/Mesh/UnlitMeshComponent.h"
#include <vector>
#include <cmath>

namespace game_entry::StarRelay
{
namespace
{
using namespace toy::kit;

const Vector3 Gold(1.f, .83f, .16f);
const Vector3 Mint(.24f, 1.f, .84f);
const Vector3 Pink(1.f, .32f, .65f);
constexpr float TimeLimit = 25.f;
constexpr float PulseCooldownSec = 5.f;
constexpr float PulseDurationSec = 1.5f;
constexpr float HitProtectionSec = 1.3f;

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
    Cooldown pulseCooldown, pulse, protection;
    toy::ChoiceListActor* retry = nullptr;
    size_t collected = 0;
    float elapsed = 0;
    float penalty = 0;
    bool running = false;
    bool finished = false;

    void ValidateLayout(const SceneDesc& scene, SceneDiagnostics& report) const override
    {
        CheckRunLayout(scene, GetTerrainArea(), report);
        report.Asset("StarRelay/GameApp.cpp", "Menu", MenuFont);
        report.Asset("StarRelay/GameApp.cpp", "Pulse", PulseSound);
        report.Asset("StarRelay/GameApp.cpp", "Hit", HitSound);
        report.Asset("StarRelay/GameApp.cpp", "Collect", CollectSound);
    }

    void ValidateHud(const HudLayout& hud, SceneDiagnostics& report) const override
    {
        CheckRunHud(hud, report);
    }

    void OnLayoutLoaded() override
    {
        for (const auto& marker : GetSceneDesc()->markers)
        {
            if (marker.group == "Stars")
                stars.push_back({marker.position.x, marker.position.z});
        }
        CreatePlayAreaBoundary(Mint);
        for (auto& star : stars)
        {
            star.actor = CreateActor<toy::Actor>();
            MakeToken(*star.actor, false);
            star.actor->SetPosition(TerrainPoint(star.x, star.z, 1));
        }
        for (const auto& marker : GetSceneDesc()->markers)
        {
            if (marker.group != "Spikes" || !marker.route) continue;
            const auto& route = *marker.route;
            const auto* end = FindMarker(route.to);
            if (!end) continue;
            auto* actor = CreateActor<toy::Actor>();
            MakeToken(*actor, true);
            spikes.push_back({actor, marker.position, end->position,
                              2.f * Math::Pi / route.period, route.phase * Math::Pi / 180.f});
        }
        MoveSpikes();
    }

    void MoveSpikes()
    {
        for (const auto& spike : spikes)
        {
            const float t = .5f + .5f * std::sin(spike.speed * elapsed + spike.phase);
            const auto p = spike.start + (spike.end - spike.start) * t;
            spike.actor->SetPosition(TerrainPoint(p.x, p.z, 1));
        }
    }

    bool CanDeliver() const { return !finished && !stars.empty() && collected == stars.size(); }

    void SpawnCharacters() override
    {
        hero = SpawnLayoutPlayer("Toby");
        RegisterNPCInteraction("Master", {
            .radius = 3.5f, .prompt = "Z / A   師匠に星を渡す",
            .available = [this] { return CanDeliver(); },
            .onInteract = [this] { Finish(); }
        });

        const auto center = TerrainPoint(0, 0);
        if (!UseFixedCamera("CameraEye", "CameraTarget"))
            UseFixedCamera(center + Vector3(0, 26, -19), center);
        UpdatePlayAreaBoundary(center);
    }

    void DefineUI() override
    {
        CreateInteractionHint("Deliver");
        Hud().BindText("Score", [this](auto& score, const Vector3&) {
            score.SetFormat("STAR RELAY     星  {} / {}     残り  {:02} 秒", collected, stars.size(),
                            static_cast<int>(std::ceil(Remaining())));
        });
        Hud().BindGauge("Pulse", [this](HudGauge& gauge, const Vector3&) {
            const float progress = pulseCooldown.Progress();
            gauge.SetRatio(progress);
            gauge.SetText(std::to_string(static_cast<int>(100 * progress)) + "%");
        });
        Hud().BindText("Goal", [this](auto& goal, const Vector3& normal) {
            const auto color = (finished ? Remaining() <= 0 : protection.IsActive()) ? Pink : normal;
            if (goal.GetColor() != color) goal.SetColor(color);
            UpdateGoal(goal);
        });
        toy::ChoiceListActor::Desc menu;
        menu.font = GetApp()->GetAssetManager()->GetFont(MenuFont, 22);
        menu.pauseGame = true;
        menu.allowCancel = false;
        retry = CreateActor<toy::ChoiceListActor>(menu);
    }

    void ProcessInput(const toy::InputState& input) override
    {
        if (finished || !hero) return;
        IScene::ProcessInput(input);
        if (!finished && input.IsButtonPressed(toy::GameButton::Y) && pulseCooldown.IsReady())
        {
            running = true;
            pulseCooldown.Start(PulseCooldownSec);
            pulse.Start(PulseDurationSec);
            GetApp()->GetSoundMixer()->PlaySoundEffect2D(PulseSound, .5f);
        }
    }

    float Remaining() const { return std::max(0.f, TimeLimit - elapsed - penalty); }

    void UpdateGoal(toy::TextSpriteComponent& goal) const
    {
        if (finished)
        {
            if (Remaining() > 0) goal.SetFormat("お届け成功！　記録  {:.2f} 秒", elapsed + penalty);
            else goal.SetText("時間切れ！　もう一度挑戦しよう");
            return;
        }
        if (!hero) goal.SetText("Layout の Player 設定を確認してください");
        else if (stars.empty()) goal.SetText("Layout の Stars 設定を確認してください");
        else if (!running) goal.SetText("移動でスタート！　金色の星を集めよう");
        else if (protection.IsActive()) goal.SetText("トゲに接触！　－3 秒");
        else if (CanDeliver()) goal.SetText("師匠に届けよう！　Z / A");
        else if (pulse.IsActive()) goal.SetText("磁石発動中！　トゲも無効");
        else goal.SetText("星を全部集めて師匠へ");
    }

    void Update(float dt) override
    {
        if (finished || !hero) return;
        running = running || hero->IsMoving();
        if (!running) return;
        elapsed += dt;
        pulseCooldown.Update(dt);
        pulse.Update(dt);
        protection.Update(dt);
        MoveSpikes();
        const auto pos = hero->GetPosition();
        UpdatePlayAreaBoundary(pos);
        for (const auto& spike : spikes)
        {
            if (pulse.IsActive() || protection.IsActive() || !Near(pos, spike.actor->GetPosition(), 1.45f)) continue;
            penalty += 3;
            protection.Start(HitProtectionSec);
            GetApp()->GetSoundMixer()->PlaySoundEffect2D(HitSound, .6f);
        }
        if (Remaining() <= 0) return Finish();
        for (auto& star : stars)
        {
            if (!star.actor) continue;
            auto p = star.actor->GetPosition();
            if (pulse.IsActive() && Near(pos, p, 6))
                p += (pos - p) * std::min(1.f, 10 * dt);
            p.y = TerrainPoint(p.x, p.z, 1.f + .2f * std::sin(elapsed * 4 + star.x)).y;
            star.actor->SetPosition(p);
            if (!Near(pos, p, 1.5f)) continue;
            star.actor->DestroyActor();
            star.actor = nullptr;
            ++collected;
            GetApp()->GetSoundMixer()->PlaySoundEffect2D(CollectSound, .4f);
        }
    }

    void Finish()
    {
        finished = true;
        Hud().UpdateValues(); // 入力から直接ポーズに入る場合にも結果を表示する。
        retry->Open({"再挑戦   Z / A"}, [this](int) { RequestRestart(); });
    }
};
}

std::string Application::ConfigureGame(GameFlow& flow)
{
    flow.RegisterScene<Relay>("Run");
    PauseMenuDesc pause;
    pause.list.font = GetAssetManager()->GetFont(MenuFont, 22);
    pause.items = {{"やり直す", [&flow] { flow.RequestRestart(); }}};
    flow.EnablePauseMenu(pause);
    return "Run";
}
}
