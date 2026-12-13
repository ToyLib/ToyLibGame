#include "Engine/Debug/DebugOverlayActor.h"
#include "Engine/Core/Application.h"
#include "Engine/Runtime/InputSystem.h"
#include "Render/RenderBackendState.h"
#include "Render/IRenderer.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>

namespace toy {

DebugOverlayActor::DebugOverlayActor(Application* app)
    : Actor(app)
{
    SetActorID("DebugOverlay");
    SetAlwaysReceiveInput(true);
    SetUpdateWhilePaused(true);
    mBackendName = RenderBackendState::Get().IsVK() ? "Vulkan" : "OpenGL";
    mDeviceName = app->GetRenderer()->GetDeviceName();
}

void DebugOverlayActor::SetEnabled(bool enabled)
{
    if (enabled == IsEnabled()) return;
    if (!enabled)
    {
        mPanel.reset();
        return;
    }

    mNextSample = mSampleCount = 0;
    mSmoothedFPS = GetApp()->GetDebugStats().FPS;
    SampleStats();
    mPanel = GetApp()->GetImGuiSystem()->RegisterPanel([this] { DrawPanel(); });
}

void DebugOverlayActor::SetWireVisible(bool visible)
{
    GetApp()->SetVisibleDebuWire(visible);
}

bool DebugOverlayActor::IsWireVisible() const
{
    return GetApp()->GetVisibleDebugWire();
}

void DebugOverlayActor::SampleStats()
{
    mRefreshAccum = 0.0f;
    mSnapshot = GetApp()->GetDebugStats();
    mSnapshot.FPS = mSmoothedFPS;
}

void DebugOverlayActor::UpdateActor(float)
{
    if (!IsEnabled()) return;
    const auto& stats = GetApp()->GetDebugStats();
    const float fps = stats.FPS;
    if (fps <= 0.0f) return;

    // 瞬間的な落ち込みを残すためグラフは実測値、見出しは平滑化した値を使う。
    mFPSHistory[mNextSample] = fps;
    mNextSample = (mNextSample + 1) % HistorySize;
    mSampleCount = std::min(mSampleCount + 1, HistorySize);
    mSmoothedFPS = mSmoothedFPS == 0.0f ? fps : mSmoothedFPS * 0.8f + fps * 0.2f;

    mRefreshAccum += stats.DeltaTimeMs * 0.001f;
    if (mRefreshAccum >= mRefreshInterval) SampleStats();
}

void DebugOverlayActor::DrawFPSHistory(const Vector3& color) const
{
    if (mSampleCount < 2) return;
    const auto [low, high] = std::minmax_element(mFPSHistory.begin(), mFPSHistory.begin() + mSampleCount);
    const float top = std::max(60.0f, std::ceil(*high / 30.0f) * 30.0f);
    // 一周後は次の書き込み先が最古のサンプル。右端を常に最新にする。
    const int oldest = mSampleCount == HistorySize ? mNextSample : 0;
    ImGui::PushStyleColor(ImGuiCol_PlotLines, ImVec4(color.x, color.y, color.z, 1));
    ImGui::PlotLines("##fps", mFPSHistory.data(), mSampleCount, oldest, nullptr,
                     0.0f, top, {-1, 60});
    ImGui::PopStyleColor();
    ImGui::TextDisabled("%d frames   %.1f - %.1f FPS", mSampleCount, *low, *high);
}

void DebugOverlayActor::DrawRendererSettings()
{
    // キー操作やシーン遷移で変更された設定も反映するため、値は毎フレーム取得する。
    auto* renderer = GetApp()->GetRenderer();
    bool vsync = renderer->IsVSyncEnavle();
    bool wire = IsWireVisible();
    bool shadows = renderer->GetEnableShadow();
    if (ImGui::Checkbox("VSync (F2)", &vsync)) renderer->SetVSync(vsync);
    ImGui::SameLine(147);
    if (ImGui::Checkbox("Wireframe (F4)", &wire)) SetWireVisible(wire);
    if (ImGui::Checkbox("Shadows", &shadows)) renderer->SetEnableShadow(shadows);
}

void DebugOverlayActor::DrawPanel()
{
    // 左側の Scene Viewer と並べる。小さい画面では高さを制限してスクロールさせる。
    const auto size = ImGui::GetIO().DisplaySize;
    const float width = std::min(310.0f, std::max(1.0f, size.x - 24));
    ImGui::SetNextWindowPos({size.x - 12, 10}, ImGuiCond_Always, {1, 0});
    ImGui::SetNextWindowSizeConstraints({width, 0}, {width, std::max(1.0f, size.y - 20)});
    ImGui::SetNextWindowBgAlpha(0.90f);
    constexpr auto flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing;
    if (ImGui::Begin("Debug Monitor##ToyLib", nullptr, flags))
    {
        const auto& stats = mSnapshot;
        const ImVec4 accent(mTextColor.x, mTextColor.y, mTextColor.z, 1);
        ImGui::TextColored(accent, "F3  DEBUG MONITOR");
        ImGui::SameLine(202);
        ImGui::TextColored(accent, "%.1f FPS", stats.FPS);
        ImGui::TextWrapped("%s", mDeviceName.c_str());
        ImGui::TextDisabled("%s   %d x %d", mBackendName.c_str(), stats.ScreenW, stats.ScreenH);

        const auto timing = [](const char* label, float ms)
        {
            ImGui::TextUnformatted(label);
            ImGui::SameLine(170);
            ImGui::Text("%9.3f ms", ms);
        };
        const auto count = [](const char* label, int value)
        {
            ImGui::TextUnformatted(label);
            ImGui::SameLine(170);
            ImGui::Text("%9d", value);
        };
        if (ImGui::CollapsingHeader("Performance", ImGuiTreeNodeFlags_DefaultOpen))
        {
            DrawFPSHistory(mTextColor);
            timing("Frame", stats.DeltaTimeMs);
            timing("Update total", stats.UpdateTotalTimeMs);
            timing("Render", stats.RenderTimeMs);
        }
        if (ImGui::CollapsingHeader("Renderer", ImGuiTreeNodeFlags_DefaultOpen))
            DrawRendererSettings();
        if (ImGui::CollapsingHeader("Scene", ImGuiTreeNodeFlags_DefaultOpen))
        {
            count("Actors", stats.ActorCount);
            count("Colliders", stats.ColliderCount);
            count("Draw calls", stats.DrawCallCount);
            count("RTT calls", stats.OffDrawCallCount);
        }
        if (ImGui::CollapsingHeader("Update breakdown", ImGuiTreeNodeFlags_DefaultOpen))
        {
            timing("Game", stats.UpdateGameTimeMs);
            timing("Physics", stats.PhysicsTimeMs);
            timing("Actors", stats.ActorUpdateTimeMs);
            timing("Actor finalize", stats.ActorFinalizeTimeMs);
            timing("Sound", stats.SoundTimeMs);
            timing("Time of day", stats.TimeOfDayTimeMs);
            timing("Debug stats", stats.DebugStatsTimeMs);
        }
    }
    ImGui::End();
}

void DebugOverlayActor::ActorInput(const InputState& state)
{
    if (state.Keyboard.GetKeyState(SDL_SCANCODE_F3) == EPressed)
    {
        SetEnabled(!IsEnabled());
    }

    if (state.Keyboard.GetKeyState(SDL_SCANCODE_F4) == EPressed)
    {
        SetWireVisible(!IsWireVisible());
    }

    if (state.Keyboard.GetKeyState(SDL_SCANCODE_F2) == EPressed)
    {
        auto* renderer = GetApp()->GetRenderer();
        if (renderer)
        {
            renderer->SetVSync(!renderer->IsVSyncEnavle());
        }
    }
}

} // namespace toy
