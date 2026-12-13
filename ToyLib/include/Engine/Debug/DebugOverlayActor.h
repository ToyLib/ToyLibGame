#pragma once

#include "Engine/Core/Actor.h"
#include "Engine/Debug/DebugStats.h"
#include "Engine/Debug/ImGuiSystem.h"
#include "Utils/MathUtil.h"
#include <array>
#include <string>

namespace toy {

// 画面右上にデバッグ情報をまとめて表示する Actor
class DebugOverlayActor : public Actor
{
public:
    DebugOverlayActor(class Application* app);
    ~DebugOverlayActor() override = default;

    void UpdateActor(float) override;
    void ActorInput(const struct InputState& state) override;

    void SetEnabled(bool enabled);
    bool IsEnabled() const { return bool(mPanel); }

    void SetWireVisible(bool visible);
    bool IsWireVisible() const;

    void SetTextColor(const Vector3& color) { mTextColor = color; }

private:
    void DrawPanel();
    void SampleStats();
    void DrawFPSHistory(const Vector3& color) const;
    void DrawRendererSettings();

    ImGuiSystem::PanelHandle mPanel;
    DebugStats mSnapshot;
    static constexpr int HistorySize = 180;
    std::array<float, HistorySize> mFPSHistory{};
    int mNextSample = 0;
    int mSampleCount = 0;
    float mSmoothedFPS { 0.0f };
    Vector3 mTextColor { 0.4f, 0.86f, 0.8f };

    float mRefreshAccum { 0.0f };
    static constexpr float mRefreshInterval = 0.25f;
    std::string mBackendName;
    std::string mDeviceName;
};

} // namespace toy
