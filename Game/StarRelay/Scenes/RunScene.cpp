#include "RunScene.h"
#include "SceneChecks.h"
#include "ToyKit.h"
#include "ToyLib.h"
#include "Graphics/Mesh/UnlitMeshComponent.h"
#include <vector>
#include <cmath>

namespace game_entry::StarRelay
{
using namespace toy::kit;

namespace {

const Vector3 Gold(1.f, .83f, .16f);
const Vector3 Mint(.24f, 1.f, .84f);
const Vector3 Pink(1.f, .32f, .65f);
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
} // namespace

void RunScene::ValidateLayout(const SceneDesc& scene, SceneDiagnostics& report) const
{
    CheckRunLayout(scene, GetTerrainArea(), report);
    if (!NPCs().contains("Master")) report.BlockLayout("Master", "delivery NPC definition required");
    report.Asset("StarRelay/Scenes/RunScene.cpp", "Menu", StandardUI::FontPath);
    report.Asset("StarRelay/Scenes/RunScene.cpp", "Pulse", std::string(toy::Mount::ToyKit) + "/" + PulseSound);
    report.Asset("StarRelay/Scenes/RunScene.cpp", "Hit", std::string(toy::Mount::ToyKit) + "/" + HitSound);
    report.Asset("StarRelay/Scenes/RunScene.cpp", "Collect", std::string(toy::Mount::ToyKit) + "/" + CollectSound);
}

void RunScene::ValidateHud(const HudLayout& hud, SceneDiagnostics& report) const
{
    CheckRunHud(hud, report);
}

void RunScene::OnLayoutLoaded()
{
    CreatePlayAreaBoundary(Mint);
    for (const auto& marker : Markers().Group("Stars"))
    {
        auto* actor = CreateActor<toy::Actor>();
        MakeToken(*actor, false);
        actor->SetPosition(TerrainPoint(marker.position.x, marker.position.z, 1));
        stars.push_back({marker.position.x, actor});
    }
    for (const auto& route : Markers().Routes("Spikes"))
    {
        auto* actor = CreateActor<toy::Actor>();
        MakeToken(*actor, true);
        spikes.push_back({actor, route.start, route.end,
                          2.f * Math::Pi / route.period, Math::ToRadians(route.phase)});
    }
    MoveSpikes();
}

void RunScene::MoveSpikes()
{
    for (const auto& spike : spikes)
    {
        const float t = .5f + .5f * std::sin(spike.speed * round.Elapsed() + spike.phase);
        const auto p = spike.start + (spike.end - spike.start) * t;
        spike.actor->SetPosition(TerrainPoint(p.x, p.z, 1));
    }
}

void RunScene::SpawnCharacters()
{
    hero = SpawnLayoutPlayer("Toby");
    if (hero) hero->SetFootstepLoop(true);
    RegisterNPCInteraction("Master", {
        .radius = 3.5f, .prompt = ButtonLabel(toy::GameButton::A) + "   師匠に星を渡す",
        .available = [this] { return CanDeliver(); },
        .onInteract = [this] { Finish(); }
    });

    const auto center = TerrainPoint(0, 0);
    if (!UseFixedCamera("CameraEye", "CameraTarget"))
        UseFixedCamera(center + Vector3(0, 26, -19), center);
}

void RunScene::DefineUI()
{
    CreateInteractionHint("Deliver");
    Hud().BindText("Score", [this](auto& score, const Vector3&) {
        score.SetFormat("STAR RELAY     星  {} / {}     残り  {:02} 秒", collected, stars.size(),
                        static_cast<int>(std::ceil(round.Remaining())));
    });
    Hud().BindGauge("Pulse", [this](HudGauge& gauge, const Vector3&) {
        const float progress = pulseCooldown.Progress();
        gauge.SetRatio(progress);
        gauge.SetText(std::to_string(static_cast<int>(100 * progress)) + "%");
    });
    Hud().BindText("Goal", [this](auto& goal, const Vector3& normal) {
        const auto color = (round.Finished() ? round.Status() == TimedRound::State::TimedOut : protection.IsActive()) ? Pink : normal;
        if (goal.GetColor() != color) goal.SetColor(color);
        UpdateGoal(goal);
    });
    Hud().BindText("Controls", [this](auto& text, const Vector3&) {
        text.SetFormat("矢印 / 左スティック  移動     {}  磁石＋無敵     {}  ジャンプ・渡す     {}  ポーズ     トゲに触れると －3秒",
                       ButtonLabel(toy::GameButton::Y), ButtonLabel(toy::GameButton::A), ButtonLabel(toy::GameButton::Start));
    });
}

void RunScene::ProcessInput(const toy::InputState& input)
{
    if (LayoutBlocked() || round.Finished() || !hero) return;
    IScene::ProcessInput(input);
    if (!round.Finished() && input.IsButtonPressed(toy::GameButton::Y) && pulseCooldown.IsReady())
    {
        round.Start();
        pulseCooldown.Start(PulseCooldownSec);
        pulse.Start(PulseDurationSec);
        PlaySE(GetApp(), toy::Mount::ToyKit, PulseSound, {.volume = .5f});
    }
}

void RunScene::UpdateGoal(toy::TextSpriteComponent& goal) const
{
    if (round.Finished())
    {
        if (round.Status() == TimedRound::State::Cleared) goal.SetFormat("お届け成功！　記録  {:.2f} 秒", round.ScoreTime());
        else goal.SetText("時間切れ！　もう一度挑戦しよう");
        return;
    }
    if (!hero) goal.SetText("Layout の Player 設定を確認してください");
    else if (stars.empty()) goal.SetText("Layout の Stars 設定を確認してください");
    else if (LayoutBlocked()) goal.SetText("Layout と Master の設定を確認してください");
    else if (!round.Playing()) goal.SetText("移動でスタート！　金色の星を集めよう");
    else if (protection.IsActive()) goal.SetText("トゲに接触！　－3 秒");
    else if (CanDeliver()) goal.SetText("師匠に届けよう！　" + ButtonLabel(toy::GameButton::A));
    else if (pulse.IsActive()) goal.SetText("磁石発動中！　トゲも無効");
    else goal.SetText("星を全部集めて師匠へ");
}

void RunScene::Update(float dt)
{
    if (LayoutBlocked() || round.Finished() || !hero) return;
    if (hero->IsMoving()) round.Start();
    if (!round.Playing()) return;
    round.Update(dt);
    if (round.Finished()) return Finish();
    pulseCooldown.Update(dt);
    pulse.Update(dt);
    protection.Update(dt);
    MoveSpikes();
    const auto pos = hero->GetPosition();
    for (const auto& spike : spikes)
    {
        if (pulse.IsActive() || protection.IsActive() || !NearXZ(pos, spike.actor->GetPosition(), 1.45f)) continue;
        round.Penalize(3);
        protection.Start(HitProtectionSec);
        PlaySE(GetApp(), toy::Mount::ToyKit, HitSound, {.volume = .6f});
    }
    if (round.Finished()) return Finish();
    for (auto& star : stars)
    {
        if (!star.actor) continue;
        auto p = star.actor->GetPosition();
        if (pulse.IsActive() && NearXZ(pos, p, 6))
            p += (pos - p) * std::min(1.f, 10 * dt);
        p.y = TerrainPoint(p.x, p.z, 1.f + .2f * std::sin(static_cast<float>(round.Elapsed()) * 4 + star.x)).y;
        star.actor->SetPosition(p);
        if (!NearXZ(pos, p, 1.5f)) continue;
        star.actor->DestroyActor();
        star.actor = nullptr;
        ++collected;
        PlaySE(GetApp(), toy::Mount::ToyKit, CollectSound, {.volume = .4f});
    }
}

void RunScene::UpdatePaused(float)
{
    // ポーズ中はキャラクターの移動判定も止まるが、音源は再生を続ける。
    if (hero) hero->StopFootsteps();
}

void RunScene::Finish()
{
    if (hero) hero->StopFootsteps();
    round.Clear();
    ShowResult({.title = round.Status() == TimedRound::State::Cleared ? "CLEAR!" : "TIME UP"});
}

} // namespace game_entry::StarRelay
