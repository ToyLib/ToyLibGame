#include "Engine/Debug/LightingEditor.h"
#include "Engine/Core/Application.h"
#include "Engine/Core/Actor.h"
#include "Engine/Runtime/InputSystem.h"
#include "Graphics/Light/PointLightComponent.h"
#include "Render/IRenderer.h"
#include "Render/LightingManager.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>

namespace toy {
namespace {

void ShowVector(const char* name, const Vector3& v)
{
    ImGui::Text("%-10s %7.2f %7.2f %7.2f", name, v.x, v.y, v.z);
}

void ShowEnvironment(LightingManager& lighting)
{
    const bool automatic = lighting.IsWeatherControlled();
    ImGui::TextDisabled("Environment");
    ImGui::SameLine();
    ImGui::TextColored({0.40f, 0.86f, 0.80f, 1}, automatic ? "AUTO / Weather" : "Scene settings");
    if (!ImGui::CollapsingHeader("Environment details (read only)")) return;

    // WeatherDome が毎フレーム更新する値には書き戻さない。
    const auto& sun = lighting.GetDirectionalLight();
    if (sun.Position != sun.Target) ShowVector("Direction", sun.GetDirection());
    else ImGui::TextDisabled("Direction  unset");
    ShowVector("Diffuse", sun.DiffuseColor);
    ShowVector("Specular", sun.SpecColor);
    ImGui::Text("Sun         %.2f", lighting.GetSunIntensity());
    ShowVector("Ambient", lighting.GetAmbientColor());
    ShowVector("Fog color", lighting.GetFogColor());
    ImGui::Text("Fog range   %.2f - %.2f", lighting.GetFogMinDist(), lighting.GetFogMaxDist());
}

void EditLight(PointLightComponent& light)
{
    bool enabled = light.IsEnabled();
    if (ImGui::Checkbox("Enabled", &enabled)) light.SetEnabled(enabled);
    ShowVector("Position", light.GetPosition());

    ImGui::PushItemWidth(210);
    const auto& c = light.GetColor();
    float rgb[] = {c.x, c.y, c.z};
    if (ImGui::ColorEdit3("Color", rgb, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR))
        light.SetColor(Vector3(std::max(0.f, rgb[0]), std::max(0.f, rgb[1]), std::max(0.f, rgb[2])));

    // HDR や大きなステージ向けに上限を固定しない。定数項は減衰式のゼロ除算を防ぐ。
    auto edit = [&](const char* name, float value, float speed, float minimum, auto setter)
    {
        if (ImGui::DragFloat(name, &value, speed, 0, 0, "%.3f") && std::isfinite(value))
            (light.*setter)(std::max(minimum, value));
    };
    edit("Intensity", light.GetIntensity(), 0.05f, 0, &PointLightComponent::SetIntensity);
    edit("Radius", light.GetRadius(), 0.2f, 0, &PointLightComponent::SetRadius);
    if (ImGui::TreeNode("Attenuation"))
    {
        edit("Constant", light.GetConstant(), 0.01f, 0.001f, &PointLightComponent::SetConstant);
        edit("Linear", light.GetLinear(), 0.001f, 0, &PointLightComponent::SetLinear);
        edit("Quadratic", light.GetQuadratic(), 0.001f, 0, &PointLightComponent::SetQuadratic);
        ImGui::TreePop();
    }
    ImGui::PopItemWidth();
}

} // namespace

void LightingEditor::ProcessInput(const InputState& state)
{
    if (state.Keyboard.GetKeyState(SDL_SCANCODE_F9) == EPressed)
        SetEnabled(!IsEnabled());
}

void LightingEditor::SetEnabled(bool enabled)
{
    if (enabled == IsEnabled()) return;
    if (enabled) mPanel = mApp.GetImGuiSystem()->RegisterPanel([this] { DrawPanel(); });
    else mPanel.reset();
}

void LightingEditor::DrawPanel()
{
    auto lighting = mApp.GetRenderer()->GetLightingManager();
    if (!lighting) return;

    // F3 / F10 と併用できるようにタイトルバーをドラッグして移動できる。
    const auto size = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos({24, 28}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({382, std::min(490.f, size.y - 48)}, ImGuiCond_FirstUseEver);
    bool open = true;
    if (ImGui::Begin("F9  Lighting Editor", &open, ImGuiWindowFlags_NoSavedSettings))
    {
        ShowEnvironment(*lighting);
        ImGui::Separator();
        // ライトの生成・破棄に追従するため、フレームをまたいで参照を保持しない。
        const auto& lights = lighting->GetPointLights();
        ImGui::TextColored({0.40f, 0.86f, 0.80f, 1}, "Point lights  (%zu)", lights.size());
        ImGui::TextDisabled("Live preview / not saved");
        if (lights.empty()) ImGui::TextDisabled("No point lights in this scene.");
        int active = 0;
        for (size_t i = 0; i < lights.size(); ++i)
        {
            auto* light = lights[i];
            if (!light) continue;
            ImGui::PushID(light);
            const auto name = light->GetOwner()->GetActorID();
            const bool expanded = ImGui::TreeNodeEx("light", i == 0 ? ImGuiTreeNodeFlags_DefaultOpen : 0,
                                                    "%02zu  %s", i + 1, name.c_str());
            if (expanded) EditLight(*light);
            if (light->IsEnabled() && ++active > kMaxScenePointLights)
                ImGui::TextDisabled("Outside renderer limit (%d)", kMaxScenePointLights);
            if (expanded) ImGui::TreePop();
            ImGui::PopID();
        }
    }
    ImGui::End();
    if (!open) SetEnabled(false);
}

} // namespace toy
