#pragma once

#include "Engine/Developer/DebugStats.h"
#include "Asset/AssetManager.h"
#include <optional>
#include "Render/GpuProfile.h"
#include "KitDeveloper/ImGuiSystem.h"
#include "Utils/MathUtil.h"
#include <array>
#include <string>

namespace toy {

class Application;

//=============================================================================
// DebugMonitor
//  開発者モードで ImGuiSystem が所有する監視パネル。
//  Actor として登録しないため、計測対象の個体数や更新順に影響しない。
//=============================================================================
class DebugMonitor
{
public:
    explicit DebugMonitor(Application& app);
    DebugMonitor(const DebugMonitor&) = delete;
    DebugMonitor& operator=(const DebugMonitor&) = delete;

    void Update();
    void ProcessInput(const struct InputState& state);

    void SetEnabled(bool enabled);
    bool IsEnabled() const { return bool(mPanel); }

    void SetWireVisible(bool visible);
    bool IsWireVisible() const;
    bool AreDebugLinesVisible() const;

    void SetTextColor(const Vector3& color) { mTextColor = color; }

private:
    void DrawPanel();
    void SampleStats();
    void DrawFPSHistory(const Vector3& color) const;
    void DrawRendererSettings();

    Application& mApp;
    DebugStats mSnapshot;
    GpuProfile mGpuSnapshot;
    std::optional<AssetStats> mAssetSnapshot;
    static constexpr int HistorySize { 180 };
    std::array<float, HistorySize> mFPSHistory{};
    int mNextSample    { 0 };
    int mSampleCount   { 0 };
    float mSmoothedFPS { 0.0f };
    Vector3 mTextColor { 0.4f, 0.86f, 0.8f };

    float mRefreshAccum { 0.0f };
    static constexpr float mRefreshInterval { 0.25f };
    std::string mBackendName;
    std::string mDeviceName;
    ImGuiSystem::PanelHandle mPanel;
    Vector2 mPanelPosition { 12.f, 10.f };
};

} // namespace toy
