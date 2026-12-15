#include "Graphics/Effect/ParticleDefinition.h"
#include <imgui.h>

namespace toy {
bool EditParticles(Application& app, std::vector<ParticleRef>& refs, bool environment)
{
    if (!ImGui::CollapsingHeader("Particles")) return false;
    bool changed = false;
    ImGui::PushID("Particles");
    auto choices = [&](std::string& type) {
        auto ids = ParticleIds(app);
        if (ids.empty()) ImGui::TextDisabled("No definitions in Studio/Particles");
        for (const auto& id : ids)
            if (ImGui::Selectable(id.c_str(), type == id)) { type = id; changed = true; }
    };
    for (int i = 0; i < int(refs.size()); ++i)
    {
        ImGui::PushID(i);
        auto& r = refs[i];
        if (ImGui::BeginCombo("Effect",r.type.c_str()))
        {
            choices(r.type);
            ImGui::EndCombo();
        }
        changed |= ImGui::DragFloat3("Offset",&r.offset.x,.05f);
        changed |= ImGui::DragFloat("Scale",&r.scale,.01f,.01f,100,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        if (environment) changed |= ImGui::Checkbox("Follow camera",&r.followCamera);
        if (ImGui::SmallButton("Remove"))
        {
            refs.erase(refs.begin()+i);
            changed = true;
            ImGui::PopID();
            break;
        }
        ImGui::Separator();
        ImGui::PopID();
    }
    if (ImGui::Button("+ Particle")) ImGui::OpenPopup("Add");
    if (ImGui::BeginPopup("Add"))
    {
        std::string type;
        choices(type);
        if (!type.empty()) refs.push_back({type, Vector3::Zero, 1, environment});
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    changed |= ImGui::Button("Replay");
    ImGui::PopID();
    return changed;
}
}
