#include "KitDeveloper/DebugMonitor.h"
#include "Engine/Core/Application.h"
#include "Input/InputSystem.h"
#include "Render/RenderBackendState.h"
#include "Render/IRenderer.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace toy {

DebugMonitor::DebugMonitor(Application& app)
    : mApp(app)
{
    mBackendName = RenderBackendState::Get().IsVK() ? "Vulkan" : "OpenGL";
    mDeviceName = mApp.GetRenderer()->GetDeviceName();
}

void DebugMonitor::SetEnabled(bool enabled)
{
    // 表示状態に変化がなければ、パネルの登録状態を維持する。
    if (enabled == IsEnabled())
    {
        return;
    }
    if (!enabled)
    {
        if (auto* renderer = mApp.GetRenderer()) renderer->SetGpuProfileMode(GpuProfileMode::Off);
        mPanel.reset();
        return;
    }

    auto* gui = ImGuiSystem::Get(mApp);
    if (!gui) return;
    mNextSample = mSampleCount = 0;
    mSmoothedFPS = mApp.GetDebugStats().FPS;
    SampleStats();
    mPanel = gui->RegisterPanel([this] { DrawPanel(); });
}

void DebugMonitor::SetWireVisible(bool visible)
{
    mApp.SetVisibleDebuWire(visible);
}

bool DebugMonitor::IsWireVisible() const
{
    return mApp.GetVisibleDebugWire();
}

bool DebugMonitor::AreDebugLinesVisible() const
{
    return mApp.AreDebugLinesVisible();
}

void DebugMonitor::SampleStats()
{
    mRefreshAccum = 0.0f;
    mSnapshot = mApp.GetDebugStats();
    mAssetSnapshot.reset();
    mGpuSnapshot = mApp.GetRenderer()->GetGpuProfile();
    mSnapshot.FPS = mSmoothedFPS;
}

void DebugMonitor::Update()
{
    if (!IsEnabled())
    {
        return;
    }
    const auto& stats = mApp.GetDebugStats();
    const float fps = stats.FPS;
    if (fps <= 0.0f)
    {
        return;
    }

    // 瞬間的な落ち込みを残すためグラフは実測値、見出しは平滑化した値を使う。
    mFPSHistory[mNextSample] = fps;
    mNextSample = (mNextSample + 1) % HistorySize;
    mSampleCount = std::min(mSampleCount + 1, HistorySize);
    mSmoothedFPS = mSmoothedFPS == 0.0f ? fps : mSmoothedFPS * 0.8f + fps * 0.2f;

    mRefreshAccum += stats.DeltaTimeMs * 0.001f;
    if (mRefreshAccum >= mRefreshInterval)
    {
        SampleStats();
    }
}

void DebugMonitor::DrawFPSHistory(const Vector3& color) const
{
    if (mSampleCount < 2)
    {
        return;
    }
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

void DebugMonitor::DrawRendererSettings()
{
    // キー操作やシーン遷移で変更された設定も反映するため、値は毎フレーム取得する。
    auto* renderer = mApp.GetRenderer();
    bool vsync = renderer->IsVSyncEnabled();
    bool wire = IsWireVisible();
    bool shadows = renderer->IsShadowEnabled();
    if (ImGui::Checkbox("VSync (F2)", &vsync))
    {
        renderer->SetVSync(vsync);
    }
    ImGui::SameLine(147);
    if (ImGui::Checkbox("Wireframe (F4)", &wire))
    {
        SetWireVisible(wire);
    }
    bool lines = AreDebugLinesVisible();
    if (ImGui::Checkbox("Lines (F5)", &lines)) mApp.SetDebugLinesVisible(lines);
    ImGui::SameLine(147);
    if (ImGui::Checkbox("Shadows (F6)", &shadows))
    {
        renderer->SetShadowEnabled(shadows);
    }
}

static void DrawGpuProfile(IRenderer& renderer, GpuProfile& snapshot)
{
    const auto& profile = renderer.GetGpuProfile();
    if (profile.capability == GpuProfileMode::Off)
    {
        ImGui::TextDisabled("GPU timing unavailable");
        return;
    }
    bool enabled = profile.mode != GpuProfileMode::Off;
    if (ImGui::Checkbox("GPU profiling", &enabled))
        renderer.SetGpuProfileMode(enabled ? profile.capability : GpuProfileMode::Off);
    if (!enabled) return;

    if (profile.capability == GpuProfileMode::Passes)
    {
        ImGui::SameLine();
        bool details = profile.mode == GpuProfileMode::Passes;
        if (ImGui::Checkbox("Details", &details))
            renderer.SetGpuProfileMode(details ? GpuProfileMode::Passes : GpuProfileMode::Frame);
    }
    else ImGui::TextDisabled("Frame timer only");

    // Show the first available result immediately, then follow the CPU panel cadence.
    if (profile.session != snapshot.session || !snapshot.latest.frame) snapshot = profile;
    const auto& result = snapshot.latest;
    if (profile.missed)
        ImGui::TextDisabled("Missed %llu", static_cast<unsigned long long>(profile.missed));
    if (!result.frame)
    {
        ImGui::TextDisabled("Waiting for GPU results");
        return;
    }
    auto duration = [](double ms) {
        ImGui::SameLine(170);
        if (ms == 0) ImGui::TextDisabled("  unresolved");
        else if (ms < 0.001) ImGui::TextDisabled("  < 0.001 ms");
        else ImGui::Text("%9.3f ms", ms);
    };
    ImGui::TextUnformatted("GPU Frame");
    duration(result.ms);
    ImGui::TextDisabled("Frame %llu   Delay %llu",
        static_cast<unsigned long long>(result.frame),
        static_cast<unsigned long long>(snapshot.frame - result.frame));
    if (result.count && ImGui::TreeNodeEx("GPU passes", ImGuiTreeNodeFlags_DefaultOpen))
    {
        if (profile.groupColorScopes) ImGui::TextDisabled("Grouped by render target");
        for (unsigned i = 0; i < result.count; ++i)
        {
            const auto& pass = result.passes[i];
            if (pass.index < 0) ImGui::TextUnformatted(pass.name);
            else ImGui::Text("%s[%d]", pass.name, pass.index);
            duration(pass.ms);
        }
        if (result.omitted) ImGui::TextDisabled("%u omitted", result.omitted);
        ImGui::TreePop();
    }
}

void DebugMonitor::DrawPanel()
{
    // F3 を閉じて ImGui が再生成されても、ゲーム起動中は移動先を保つ。
    const auto size = ImGui::GetIO().DisplaySize;
    const float width = std::min(310.0f, std::max(1.0f, size.x - 24));
    ImGui::SetNextWindowPos({std::clamp(mPanelPosition.x, 0.f, std::max(0.f, size.x - width)),
                             std::clamp(mPanelPosition.y, 0.f, std::max(0.f, size.y - 36.f))},
                            ImGuiCond_Appearing);
    ImGui::SetNextWindowSizeConstraints({width, 0}, {width, std::max(1.0f, size.y - 20)});
    ImGui::SetNextWindowBgAlpha(0.90f);
    constexpr auto flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                           ImGuiWindowFlags_NoFocusOnAppearing;
    const auto& stats = mSnapshot;
    // FPS が変わっても同じウィンドウとして扱う。
    char title[96];
    std::snprintf(title, sizeof(title), "F3  Debug Monitor    %.1f FPS###ToyLibDebugMonitor", stats.FPS);
    if (ImGui::Begin(title, nullptr, flags))
    {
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
            DrawGpuProfile(*mApp.GetRenderer(), mGpuSnapshot);
        }
        if (ImGui::CollapsingHeader("Renderer", ImGuiTreeNodeFlags_DefaultOpen))
        {
            DrawRendererSettings();
        }
        if (ImGui::CollapsingHeader("Scene", ImGuiTreeNodeFlags_DefaultOpen))
        {
            count("Actors", stats.ActorCount);
            count("Colliders", stats.ColliderCount);
            count("Draw calls", stats.DrawCallCount);
            count("  Shadow calls", stats.ShadowDrawCallCount);
            count("Queue items", stats.DrawObjectCount);
            count("Captures", stats.CaptureCount);
            count("RTT queue items", stats.OffDrawObjectCount);
            count("RTT calls", stats.OffDrawCallCount);
        }
        if (ImGui::CollapsingHeader("Assets"))
        {
            // 展開中だけ他の統計と同じ間隔で集計し、毎フレームの全件走査を避ける。
            if (!mAssetSnapshot) mAssetSnapshot = mApp.GetAssetManager()->GetStats();
            const auto& assets = *mAssetSnapshot;
            const auto assetCount = [](const char* label, unsigned long long value) {
                ImGui::TextUnformatted(label);
                ImGui::SameLine(170);
                ImGui::Text("%9llu", value);
            };
            assetCount("Textures", assets.textures);
            assetCount("Meshes", assets.meshes);
            assetCount("Sound effects", assets.soundEffects);
            assetCount("Music", assets.music);
            assetCount("Fonts", assets.fonts);
            assetCount("Cache only", assets.unused);
            ImGui::Separator();
            assetCount("Cache hits", assets.hits);
            assetCount("Cache misses", assets.misses);
            assetCount("Load failures", assets.failures);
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
    const auto pos = ImGui::GetWindowPos();
    mPanelPosition = Vector2(pos.x, pos.y);
    ImGui::End();
}

void DebugMonitor::ProcessInput(const InputState& state)
{
    if (state.Keyboard.GetKeyState(SDL_SCANCODE_F3) == EPressed)
    {
        SetEnabled(!IsEnabled());
    }

    if (state.Keyboard.GetKeyState(SDL_SCANCODE_F4) == EPressed)
    {
        SetWireVisible(!IsWireVisible());
    }

    if (state.Keyboard.GetKeyState(SDL_SCANCODE_F5) == EPressed)
    {
        mApp.SetDebugLinesVisible(!AreDebugLinesVisible());
    }

    if (state.Keyboard.GetKeyState(SDL_SCANCODE_F6) == EPressed)
    {
        if (auto* renderer = mApp.GetRenderer())
        {
            renderer->SetShadowEnabled(!renderer->IsShadowEnabled());
        }
    }

    if (state.Keyboard.GetKeyState(SDL_SCANCODE_F2) == EPressed)
    {
        auto* renderer = mApp.GetRenderer();
        if (renderer)
        {
            renderer->SetVSync(!renderer->IsVSyncEnabled());
        }
    }
}

} // namespace toy
