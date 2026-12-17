#include "HudEditor.h"
#include "KitStudio/StudioPaths.h"
#include "Engine/Core/Application.h"
#include "KitDeveloper/EditorUI.h"
#include "Utils/JsonHelper.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace toy::kit {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
constexpr const char* kinds[] = {"Panel", "Gauge", "Text", "MessageBox", "Image"};
constexpr const char* anchors[] = {"TopLeft","Top","TopRight","Left","Center","Right",
                                   "BottomLeft","Bottom","BottomRight"};

std::string Read(const fs::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    if (!stream) throw std::runtime_error("Cannot read HUD file");
    return std::string(std::istreambuf_iterator<char>(stream), {});
}

// 親を変えても元のスロットに付いていた独自フィールドを ID で引き継ぐ。
void IndexSlots(const Json& slots, std::map<std::string, Json>& index)
{
    for (const auto& item : slots)
    {
        auto& copy = index[item.at("id").get<std::string>()];
        copy = item;
        copy.erase("children");
        if (item.contains("children")) IndexSlots(item.at("children"), index);
    }
}

void MergeSlots(Json& edited, const std::map<std::string, Json>& index)
{
    for (auto& item : edited)
    {
        const auto old = index.find(item.at("id").get<std::string>());
        if (old != index.end())
        {
            auto target = old->second;
            auto& layout = target.at("layout");
            for (auto key : {"anchor", "pivot", "offset", "size", "stretch", "stretchMargin"})
                layout.erase(key);
            if (!item.contains("nineSlice") && item.at("type") == "Image") target.erase("nineSlice");
            target.erase("label");
            if (item.contains("widget") && target.contains("widget"))
            {
                for (auto key : {"color", "alpha", "font", "fontSize", "text"})
                    target["widget"].erase(key);
            }
            else target.erase("widget");
            target.merge_patch(item);
            item = std::move(target);
        }
        if (item.contains("children")) MergeSlots(item["children"], index);
    }
}

HudSlot* Find(std::vector<HudSlot>& slots, const std::string& id)
{
    for (auto& slot : slots)
    {
        if (slot.id == id) return &slot;
        if (auto* nested = Find(slot.children, id)) return nested;
    }
    return nullptr;
}

struct ParentChange
{
    std::string id, parent;
};

void DropTarget(const std::string& parent, ParentChange& change)
{
    if (!ImGui::BeginDragDropTarget()) return;
    if (const auto* payload = ImGui::AcceptDragDropPayload("HUD_SLOT"))
        change = {static_cast<const char*>(payload->Data), parent};
    ImGui::EndDragDropTarget();
}

void List(std::vector<HudSlot>& slots, std::string& selected, ParentChange& change)
{
    for (auto& slot : slots)
    {
        ImGui::PushID(slot.id.c_str());
        std::string title = slot.id;
        if (slot.type == HudSlotType::Image)
            title += "   [Image " + std::to_string(slot.drawOrder) + "]";
        if (ImGui::Selectable(title.c_str(), selected == slot.id)) selected = slot.id;
        if (ImGui::BeginDragDropSource())
        {
            ImGui::SetDragDropPayload("HUD_SLOT", slot.id.c_str(), slot.id.size()+1);
            ImGui::TextUnformatted(slot.id.c_str());
            ImGui::EndDragDropSource();
        }
        if (slot.CanParent()) DropTarget(slot.id, change);
        if (!slot.children.empty())
        {
            ImGui::Indent();
            List(slot.children, selected, change);
            ImGui::Unindent();
        }
        ImGui::PopID();
    }
}

struct Location
{
    std::vector<HudSlot>* siblings = nullptr;
    size_t index = 0;
    std::string parent;
};

Location Locate(std::vector<HudSlot>& slots, const std::string& id, const std::string& parent = {})
{
    for (size_t i = 0; i < slots.size(); ++i)
    {
        if (slots[i].id == id) return {&slots, i, parent};
        auto child = Locate(slots[i].children, id, slots[i].id);
        if (child.siblings) return child;
    }
    return {};
}

void ParentOptions(const std::vector<HudSlot>& slots, const std::string& selected,
                   const std::string& current, ParentChange& change)
{
    for (const auto& slot : slots)
    {
        if (slot.id == selected || !slot.CanParent()) continue;
        if (ImGui::Selectable(slot.id.c_str(), current == slot.id)) change = {selected, slot.id};
        ParentOptions(slot.children, selected, current, change);
    }
}

struct Box
{
    HudSlot* slot;
    UIRect parent, rect;
};

void Collect(std::vector<Box>& boxes, std::vector<HudSlot>& slots, const UIRect& parent)
{
    for (auto& slot : slots)
    {
        const auto rect = slot.layout.Resolve(parent);
        boxes.push_back({&slot, parent, rect});
        Collect(boxes, slot.children, rect);
    }
}

Vector2 Handle(const UIRect& rect, int x, int y)
{
    return Vector2(rect.Left() + (x+1)*.5f*rect.size.x, rect.Top() + (y+1)*.5f*rect.size.y);
}
} // namespace

UIRect HudDrag::Bounds(Vector2 cursor) const
{
    const auto delta = cursor - mouse;
    UIRect result = initial;
    if (!horizontal && !vertical)
    {
        result.pos = initial.pos + delta;
        return result;
    }
    if (horizontal)
    {
        result.size.x = std::max(1.f, initial.size.x + horizontal * delta.x);
        if (horizontal < 0) result.pos.x = initial.Right() - result.size.x;
    }
    if (vertical)
    {
        result.size.y = std::max(1.f, initial.size.y + vertical * delta.y);
        if (vertical < 0) result.pos.y = initial.Bottom() - result.size.y;
    }
    return result;
}

void HudDrag::Apply(UILayout& layout, Vector2 cursor) const
{
    const auto target = Bounds(cursor);
    // 伸縮軸では size が無視される。両端の余白と offset を逆算する。
    if (horizontal)
    {
        if (layout.stretch == UIStretch::Both || layout.stretch == UIStretch::Horizontal)
            layout.stretchMargin.x = (parent.size.x - target.size.x) * .5f;
        else layout.size.x = target.size.x;
    }
    if (vertical)
    {
        if (layout.stretch == UIStretch::Both || layout.stretch == UIStretch::Vertical)
            layout.stretchMargin.y = (parent.size.y - target.size.y) * .5f;
        else layout.size.y = target.size.y;
    }
    layout.offset = Vector2::Zero;
    layout.offset = target.pos - layout.Resolve(parent).pos;
}

HudEditor::HudEditor(const fs::path& assets, const std::string& sceneID)
    : assetRoot(assets)
{
    if (!StudioPaths::ValidId(sceneID))
    {
        status = "A valid scene ID is required.";
        failed = true;
        return;
    }
    scene = sceneID;
    Reload();
}

std::vector<std::string> HudEditor::AvailableHuds() const
{
    std::vector<std::string> ids;
    std::error_code ec;
    for (fs::directory_iterator it(StudioPaths(assetRoot).Resolve(StudioPaths::Folder(StudioPaths::HUDs)), ec), end; !ec && it != end; it.increment(ec))
    {
        const auto& path = it->path();
        const auto id = path.stem().string();
        if (path.extension() == ".json" && id != scene && StudioPaths::ValidId(id) && it->is_regular_file(ec))
            ids.push_back(id);
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

void HudEditor::Assign(const std::string& hudID)
{
    if (dirty) throw std::runtime_error("Save or reload HUD before assigning.");
    if (!StudioPaths::ValidId(hudID)) throw std::runtime_error("Invalid HUD ID");
    auto current = LoadHudAssignment(assetRoot, scene);
    if (current.source != assignment.source)
        throw std::runtime_error("Scene HUD changed on disk. Reload before assigning.");
    const auto target = StudioPaths(assetRoot).Resolve(StudioPaths::HUD(hudID));
    if (hudID != scene || fs::exists(target)) LoadHudLayout(target);
    if (current.hudID != hudID)
    {
        auto data = current.source.empty() ? Json{{"version", 1}} : Json::parse(current.source);
        data["hudID"] = hudID;
        const bool saved = current.source.empty() ? JsonHelper::CreateNewFile(current.path, data)
                                                  : JsonHelper::ReplaceWithBackup(current.path, data);
        if (!saved) throw std::runtime_error("Cannot save scene HUD assignment");
    }
    Reload();
}

void HudEditor::Reload()
{
    try
    {
        RefreshTextures();
        auto nextAssignment = LoadHudAssignment(assetRoot, scene);
        auto nextFile = StudioPaths(assetRoot).Resolve(StudioPaths::HUD(nextAssignment.hudID));
        const bool exists = fs::exists(nextFile);
        if (!ready)
        {
            assignment = nextAssignment;
            candidate = assignment.hudID;
        }
        if (!exists && nextAssignment.hudID != scene)
            throw std::runtime_error("Missing shared HUD. Assign another HUD or choose Scene Default.");
        auto source = exists ? Read(nextFile) : std::string{};
        HudLayout next;
        if (exists) next = ParseHudLayout(source);
        else next.id = scene;
        assignment = std::move(nextAssignment);
        candidate = assignment.hudID;
        file = std::move(nextFile);
        hud = std::move(next);
        original = std::move(source);
        selected.clear();
        drag.reset();
        dirty = failed = false;
        ready = previewPending = true;
        status = original.empty() ? "Add a slot to create this HUD." : "";
    }
    catch (const std::exception& e) { failed = true; status = e.what(); }
}

void HudEditor::Save()
{
    if (!ready) throw std::runtime_error("No HUD loaded");
    if (LoadHudAssignment(assetRoot, scene).source != assignment.source)
        throw std::runtime_error("Scene HUD changed on disk. Reload before saving.");
    auto data = Json::parse(HudLayoutJson(hud));
    if (original.empty())
    {
        if (!JsonHelper::CreateNewFile(file, data)) throw std::runtime_error("Cannot create HUD file");
    }
    else
    {
        if (Read(file) != original) throw std::runtime_error("HUD changed on disk. Reload before saving.");
        auto merged = Json::parse(original);
        std::map<std::string, Json> index;
        IndexSlots(merged.at("slots"), index);
        MergeSlots(data.at("slots"), index);
        merged["slots"] = std::move(data.at("slots"));
        ParseHudLayout(merged.dump());
        if (!JsonHelper::ReplaceWithBackup(file, merged)) throw std::runtime_error("HUD backup or save failed");
    }
    original = Read(file);
    dirty = failed = false;
    status = "HUD saved.";
}

void HudEditor::Changed()
{
    dirty = previewPending = true;
    failed = false;
    status.clear();
}

void HudEditor::Preview(HudBindings& bindings, const UIRect& root)
{
    if (!ready) return;
    if (previewPending)
    {
        bindings.SetLayout(hud, root);
        previewPending = false;
    }
    else bindings.Resize(root);
    bindings.SetImagePreview(true);
    const auto* slot = Find(hud.slots, selected);
    if (showSample && slot && slot->type == HudSlotType::MessageBox)
        bindings.SetMessagePreview(selected, sampleText);
    else
        bindings.SetMessagePreview({}, {});
    samplePages = bindings.preview.pages;
}

bool HudEditor::Reparent(std::string id, std::string parentID, const UIRect& screen)
{
    auto source = Locate(hud.slots, id);
    if (!source.siblings) return false;
    if (source.parent == parentID) return true;
    auto& slot = source.siblings->at(source.index);
    if (!parentID.empty())
    {
        auto* parent = Find(hud.slots, parentID);
        if (!parent || !parent->CanParent() || parent == &slot || Find(slot.children, parentID))
        {
            failed = true;
            status = "Choose a parent outside the selected subtree.";
            return false;
        }
    }

    const auto rects = hud.Resolve(screen);
    const auto& target = rects.at(id);
    const auto& parentRect = parentID.empty() ? screen : rects.at(parentID);
    // 伸縮軸は新しい親の幅・高さから余白を計算し直す。
    auto& layout = slot.layout;
    if (layout.stretch == UIStretch::Horizontal || layout.stretch == UIStretch::Both)
        layout.stretchMargin.x = (parentRect.size.x - target.size.x) * .5f;
    if (layout.stretch == UIStretch::Vertical || layout.stretch == UIStretch::Both)
        layout.stretchMargin.y = (parentRect.size.y - target.size.y) * .5f;
    layout.offset = Vector2::Zero;
    layout.offset = target.pos - layout.Resolve(parentRect).pos;

    HudSlot moved = std::move(slot);
    source.siblings->erase(source.siblings->begin() + source.index);
    // erase で移動先のアドレスも変わり得るので ID で引き直す。
    auto& destination = parentID.empty() ? hud.slots : Find(hud.slots, parentID)->children;
    destination.push_back(std::move(moved));
    selected = id;
    CancelDrag();
    Changed();
    return true;
}

void HudEditor::AddSlot()
{
    if (!StudioPaths::ValidId(newId) || Find(hud.slots, newId))
    {
        status = "Use a unique ID starting with a letter (A-Z, a-z, 0-9, _).";
        failed = true;
        return;
    }
    HudSlot slot;
    slot.id = newId;
    slot.type = static_cast<HudSlotType>(newType);
    slot.layout.anchor = UIAnchor::Center;
    slot.layout.size = Vector2(240, newType == 0 || newType == 3 ? 120 : 32);
    if (slot.type == HudSlotType::Image)
    {
        RefreshTextures();
        slot.layout.size = Vector2(128,128);
    }
    auto* parent = Find(hud.slots, selected);
    if (parent && parent->CanParent()) parent->children.push_back(slot);
    else hud.slots.push_back(slot);
    selected = newId;
    newId.clear();
    Changed();
}

void HudEditor::WidgetInspector(HudSlot& slot)
{
    if (slot.type == HudSlotType::Gauge && ImGui::InputText("Label", &slot.label)) Changed();
    bool enabled = slot.widget.has_value();
    if (ImGui::Checkbox("Create widget", &enabled))
    {
        if (enabled) slot.widget.emplace();
        else slot.widget.reset();
        Changed();
    }
    ImGui::SetItemTooltip("有効にすると HUD から部品を生成します。同じ ID の C++ 部品があればそちらを優先します。");
    if (!enabled) return;

    auto& w = *slot.widget;
    float rgb[] = {w.color.x, w.color.y, w.color.z};
    if (ImGui::ColorEdit3("Color", rgb))
    {
        w.color = Vector3(rgb[0], rgb[1], rgb[2]);
        Changed();
    }
    if (slot.type == HudSlotType::Panel)
    {
        if (ImGui::SliderFloat("Opacity", &w.alpha, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp)) Changed();
        return;
    }
    if (ImGui::BeginCombo("Font", w.font.c_str()))
    {
        if (ImGui::IsWindowAppearing())
            fonts = StudioPaths(assetRoot).AssetFiles(StudioPaths::Font, {".ttf", ".otf", ".ttc"});
        for (const auto& font : fonts)
            if (ImGui::Selectable(font.c_str(), font == w.font)) { w.font = font; Changed(); }
        ImGui::EndCombo();
    }
    if (ImGui::DragInt("Font size", &w.fontSize, 1, 1, 256, "%d", ImGuiSliderFlags_AlwaysClamp)) Changed();
    if (slot.type != HudSlotType::Text) return;
    bool fixed = w.text.has_value();
    if (ImGui::Checkbox("Fixed text", &fixed))
    {
        if (fixed) w.text.emplace();
        else w.text.reset();
        Changed();
    }
    if (w.text && ImGui::InputTextMultiline("Text", &*w.text, {-1, ImGui::GetTextLineHeight() * 3})) Changed();
}

void HudEditor::RefreshTextures()
{
    measuredTexture.clear();
    const StudioPaths paths(assetRoot);
    textures = paths.Files(StudioPaths::Textures, {".png", ".jpg", ".jpeg", ".bmp"});
}

void HudEditor::ImageInspector(HudSlot& slot)
{
    if (ImGui::InputInt("Draw Order", &slot.drawOrder)) Changed();
    ImGui::SetItemTooltip("大きい値ほど手前に表示します。鬼退治のゲージは 90 ～ 93 です。");
    std::string source = "Texture";
    if (!slot.capturePreset.empty()) source = "Preset / " + slot.capturePreset;
    if (!slot.captureId.empty()) source = "Instance / " + slot.captureId;
    if (ImGui::BeginCombo("Source", source.c_str()))
    {
        const bool file = slot.captureId.empty() && slot.capturePreset.empty();
        if (ImGui::Selectable("Texture", file) && !file)
        {
            slot.captureId.clear();
            slot.capturePreset.clear();
            Changed();
        }
        auto choices = [&](const char* title, const auto& ids, std::string& selected, std::string& other) {
            if (ids.empty()) return;
            ImGui::SeparatorText(title);
            ImGui::PushID(title);
            for (const auto& id : ids)
            {
                if (!ImGui::Selectable(id.c_str(), id == selected)) continue;
                slot.texture.clear();
                slot.nineSlice = {};
                other.clear();
                selected = id;
                Changed();
            }
            ImGui::PopID();
        };
        choices("SceneCapture / Presets", capturePresets, slot.capturePreset, slot.captureId);
        choices("SceneCapture / Instances", captureIds, slot.captureId, slot.capturePreset);
        ImGui::EndCombo();
    }
    if (!slot.capturePreset.empty() || !slot.captureId.empty())
    {
        const bool preset = !slot.capturePreset.empty();
        const auto& ids = preset ? capturePresets : captureIds;
        const auto& id = preset ? slot.capturePreset : slot.captureId;
        if (std::find(ids.begin(), ids.end(), id) == ids.end())
            ImGui::TextColored({1,.55f,.4f,1}, "Capture not found in scene");
        return;
    }
    const auto display = [](const std::string& path) {
        static const auto prefix = StudioPaths::Prefix(StudioPaths::Textures);
        return path.starts_with(prefix) ? path.c_str() + prefix.size() : path.c_str();
    };
    ImGui::TextDisabled("Texture   /   Studio/Textures");
    ImGui::SetNextItemWidth(-100);
    if (ImGui::BeginCombo("##texture", slot.texture.empty() ? "(None)" : display(slot.texture)))
    {
        if (ImGui::Selectable("(None)", slot.texture.empty()) && !slot.texture.empty())
        {
            slot.texture.clear();
            Changed();
        }
        for (const auto& path : textures)
        {
            const bool active = path == slot.texture;
            if (ImGui::Selectable(display(path), active) && !active)
            {
                slot.texture = path;
                Changed();
            }
            if (active) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button("Refresh"))
    {
        RefreshTextures();
        previewPending = true;
    }
    if (!slot.texture.empty() && !std::binary_search(textures.begin(), textures.end(), slot.texture))
        ImGui::TextColored({1,.55f,.4f,1}, "Texture not found in list");
    else if (textures.empty()) ImGui::TextDisabled("Add PNG, JPG or BMP files and refresh.");
    auto& slice = slot.nineSlice;
    if (ImGui::Checkbox("9-Slice", &slice.enabled)) Changed();
    ImGui::SetItemTooltip("四隅を保ち、辺と中央を引き伸ばします。境界は元画像の端からのピクセル数です。");
    if (!slice.enabled) return;
    if (measuredTexture != slot.texture)
    {
        measuredTexture = slot.texture;
        sourceWidth = sourceHeight = 0;
        if (!slot.texture.empty())
        {
            if (auto* surface = IMG_Load((StudioPaths(assetRoot).Resolve(slot.texture)).string().c_str()))
            {
                sourceWidth = surface->w;
                sourceHeight = surface->h;
                SDL_DestroySurface(surface);
            }
        }
    }
    if (sourceWidth) ImGui::TextDisabled("Source  %d x %d px", sourceWidth, sourceHeight);
    auto edges = [&](const char* label, int& a, int& b) {
        int values[] = {a,b};
        if (ImGui::DragInt2(label, values, 1.f, 0, 16384, "%d", ImGuiSliderFlags_AlwaysClamp))
        {
            a = values[0];
            b = values[1];
            Changed();
        }
    };
    edges("Border L/T", slice.left, slice.top);
    edges("Border R/B", slice.right, slice.bottom);
    if (ImGui::DragFloat("Corner Scale", &slice.cornerScale, .01f, .01f, 100.f, "%.2f", ImGuiSliderFlags_AlwaysClamp))
        Changed();
    if (sourceWidth && !slice.Fits(sourceWidth, sourceHeight))
        ImGui::TextColored({1,.65f,.3f,1}, "中央が 1px 以上残るように境界を調整してください。現在は通常表示です。");
}

void HudEditor::DrawPanel(const UIRect& screen)
{
    if (!scene.empty())
    {
        ImGui::BeginDisabled(dirty);
        ImGui::SetNextItemWidth(-115);
        const auto local = scene + " (Scene Default)";
        if (ImGui::BeginCombo("##sceneHUD", candidate == scene ? local.c_str() : candidate.c_str()))
        {
            if (ImGui::Selectable(local.c_str(), candidate == scene)) candidate = scene;
            for (const auto& id : AvailableHuds())
                if (ImGui::Selectable(id.c_str(), candidate == id)) candidate = id;
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(candidate.empty() || candidate == assignment.hudID);
        if (ImGui::Button("Assign HUD"))
        {
            try { Assign(candidate); }
            catch (const std::exception& ex) { failed = true; status = ex.what(); }
        }
        ImGui::SetItemTooltip("現在のシーンに選択した HUD を割り当てて保存します。");
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        if (dirty) ImGui::TextDisabled("Save or reload before switching HUD.");
        if (!file.empty()) ImGui::TextDisabled("%s  /  %s", scene.c_str(), file.lexically_relative(assetRoot).generic_string().c_str());
        if (ready && assignment.hudID != scene)
            ImGui::TextColored({1,.8f,.4f,1}, "共有中。Save HUD で参照元の HUD も更新されます。");
    }
    ImGui::BeginDisabled(!dirty || !ready);
    if (editor::FileButton("Save HUD", editor::Action::FirstSave))
    {
        try { Save(); }
        catch (const std::exception& e) { failed = true; status = e.what(); }
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(scene.empty());
    if (editor::FileButton("Reload"))
    {
        if (dirty) ImGui::OpenPopup("Reload HUD?");
        else Reload();
    }
    ImGui::EndDisabled();
    if (ImGui::BeginPopupModal("Reload HUD?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Discard unsaved HUD changes?");
        if (ImGui::Button("Discard")) { Reload(); ImGui::CloseCurrentPopup(); }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    ImGui::Checkbox("IDs", &showNames);
    ImGui::SameLine();
    if (ImGui::Checkbox("Guides", &showGuides)) CancelDrag();
    if (!status.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, failed ? ImVec4(1,.55f,.4f,1) : ImVec4(.4f,.9f,.7f,1));
        ImGui::TextWrapped("%s", status.c_str());
        ImGui::PopStyleColor();
    }
    if (!ready) return;
    ImGui::TextDisabled("Drag a box to move. Drag its handles to resize.");
    ImGui::SeparatorText("Slots");
    ParentChange change;
    ImGui::BeginChild("HUD slots", {0, ImGui::GetTextLineHeightWithSpacing() * 9}, ImGuiChildFlags_Borders);
    if (ImGui::Selectable("Screen", selected.empty())) selected.clear();
    DropTarget("", change);
    ImGui::Indent();
    List(hud.slots, selected, change);
    ImGui::Unindent();
    ImGui::EndChild();
    if (!change.id.empty())
    {
        Reparent(change.id, change.parent, screen);
        return;
    }
    auto* slot = Find(hud.slots, selected);
    const bool nested = slot && slot->CanParent();
    ImGui::SetNextItemWidth(130);
    ImGui::Combo("##newType", &newType, kinds, IM_ARRAYSIZE(kinds));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-112);
    ImGui::InputTextWithHint("##slotID", "New slot ID", &newId);
    ImGui::SameLine();
    if (ImGui::Button(nested ? "+ Child" : "+ Slot"))
    {
        AddSlot();
        return;
    }
    if (!slot) return;
    ImGui::SeparatorText("Inspector");
    ImGui::TextColored({.4f,.9f,.78f,1}, "%s   /   %s", slot->id.c_str(), kinds[static_cast<int>(slot->type)]);
    const auto parent = Locate(hud.slots, selected).parent;
    if (ImGui::BeginCombo("Parent", parent.empty() ? "Screen" : parent.c_str()))
    {
        if (ImGui::Selectable("Screen (root)", parent.empty())) change = {selected, ""};
        ParentOptions(hud.slots, selected, parent, change);
        ImGui::EndCombo();
    }
    if (!change.id.empty())
    {
        Reparent(change.id, change.parent, screen);
        return;
    }
    if (slot->type == HudSlotType::Image) ImageInspector(*slot);
    if (slot->type == HudSlotType::MessageBox)
    {
        auto& style = slot->message;
        if (ImGui::Checkbox("Default Background", &style.showBackground)) Changed();
        ImGui::SetItemTooltip("標準の背景を表示します。本文と子画像には影響しません。");
        if (ImGui::Checkbox("Default Border", &style.showBorder)) Changed();
        ImGui::SetItemTooltip("標準の枠線を表示します。本文と子画像には影響しません。");
        ImGui::Checkbox("Sample Text", &showSample);
        ImGui::SetItemTooltip("先頭ページを表示します。サンプル文は保存されません。");
        if (showSample)
        {
            ImGui::InputTextMultiline("##sample", &sampleText, {-1, ImGui::GetTextLineHeight() * 3.5f});
            if (samplePages == 0 && !sampleText.empty())
                ImGui::TextColored({1,.7f,.3f,1}, "本文が入りません。余白または枠のサイズを調整してください。");
            if (samplePages > 1) ImGui::TextDisabled("Page 1 / %d", samplePages);
        }
        auto pair = [&](const char* label, Vector2& v, float minimum) {
            float xy[] = {v.x, v.y};
            if (ImGui::DragFloat2(label, xy, 1.f, minimum, 16384, "%.1f", ImGuiSliderFlags_AlwaysClamp))
            {
                v.Set(xy[0], xy[1]);
                Changed();
            }
        };
        pair("Text Offset X/Y", style.textOffset, -16384);
        pair("Padding L/T", style.start, 0);
        pair("Padding R/B", style.end, 0);
        ImGui::Separator();
    }
    if (slot->type == HudSlotType::Panel || slot->type == HudSlotType::Text || slot->type == HudSlotType::Gauge)
        WidgetInspector(*slot);
    auto& l = slot->layout;
    int anchor = static_cast<int>(l.anchor);
    if (ImGui::Combo("Anchor", &anchor, anchors, IM_ARRAYSIZE(anchors)))
    {
        l.anchor = static_cast<UIAnchor>(anchor);
        Changed();
    }
    float offset[] = {l.offset.x, l.offset.y};
    if (ImGui::DragFloat2("Offset", offset, 1.f, 0, 0, "%.1f"))
    {
        l.offset.Set(offset[0], offset[1]);
        Changed();
    }
    float size[] = {l.size.x, l.size.y};
    if (ImGui::DragFloat2("Size", size, 1.f, 1, 16384, "%.1f", ImGuiSliderFlags_AlwaysClamp))
    {
        l.size.Set(size[0], size[1]);
        Changed();
    }
    if (l.stretch != UIStretch::None)
    {
        ImGui::TextDisabled("Stretched axes use margins instead of size.");
        float margin[] = {l.stretchMargin.x, l.stretchMargin.y};
        if (ImGui::DragFloat2("Stretch margin", margin, .5f, 0, 0, "%.1f"))
        {
            l.stretchMargin.Set(margin[0], margin[1]);
            Changed();
        }
    }
}

void HudEditor::DrawOverlay(Application& app)
{
    auto* window = app.GetSDLWindow();
    int width = 0, height = 0;
    if (!SDL_GetWindowSize(window, &width, &height) || width <= 0 || height <= 0) return;
    float x = 0, y = 0;
    SDL_GetMouseState(&x, &y);
    const auto screen = ImGui::GetIO().DisplaySize;
    const bool focused = SDL_GetMouseFocus() == window && SDL_GetKeyboardFocus() == window;
    DrawCanvas(GetUIRootRect(app.GetRenderer()), Vector2(x * screen.x / width, y * screen.y / height), focused);
}

void HudEditor::DrawCanvas(const UIRect& root, Vector2 toolMouse, bool focused)
{
    if (!ready || !showGuides) return;
    // 配置・ドラッグはゲーム座標で処理し、描画時だけツール座標へ戻す。
    // どちらも画面全体を等方スケールするので、余白を含むルートの幅から倍率を求められる。
    const auto screen = ImGui::GetIO().DisplaySize;
    if (screen.x <= 0 || screen.y <= 0 || root.size.x <= 0 || root.size.y <= 0) return;
    const float scale = screen.x / root.size.x;
    const Vector2 mouse = root.pos + toolMouse * (1.f / scale);
    const auto toTool = [&](Vector2 point) {
        const auto p = (point - root.pos) * scale;
        return ImVec2(p.x, p.y);
    };
    std::vector<Box> boxes;
    Collect(boxes, hud.slots, root);
    const bool canPick = focused && !ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow) &&
                         !ImGui::IsAnyItemActive();
    const float hit = 6.f / scale;
    auto handles = [](auto action) {
        for (int v = -1; v <= 1; ++v)
            for (int h = -1; h <= 1; ++h)
                if (h || v) action(h,v);
    };
    if (!focused) drag.reset();
    if (canPick && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        drag.reset();
        for (const auto& box : boxes)
        {
            if (box.slot->id != selected) continue;
            handles([&](int h, int v) {
                const auto d = mouse - Handle(box.rect,h,v);
                if (std::abs(d.x) <= hit && std::abs(d.y) <= hit)
                    drag = HudDrag{box.rect, box.parent, mouse, h, v};
            });
        }
        if (!drag)
        {
            // 一覧で選択した枠を最優先し、重なった未選択の枠では小さい方を拾う。
            const Box* picked = nullptr;
            for (const auto& box : boxes)
            {
                const auto& r = box.rect;
                if (mouse.x < r.Left() || mouse.x > r.Right() || mouse.y < r.Top() || mouse.y > r.Bottom()) continue;
                if (box.slot->id == selected)
                {
                    picked = &box;
                    break;
                }
                if (picked && picked->slot->type == HudSlotType::Image && box.slot->type == HudSlotType::Image)
                {
                    if (box.slot->drawOrder >= picked->slot->drawOrder) picked = &box;
                }
                else if (!picked || r.size.x * r.size.y <= picked->rect.size.x * picked->rect.size.y)
                    picked = &box;
            }
            selected.clear();
            if (picked)
            {
                selected = picked->slot->id;
                drag = HudDrag{picked->rect, picked->parent, mouse};
            }
        }
    }
    if (drag && focused)
    {
        if (auto* slot = Find(hud.slots, selected))
        {
            const auto target = drag->Bounds(mouse);
            const auto current = slot->layout.Resolve(drag->parent);
            if ((target.pos - current.pos).LengthSq() > 0.0001f || (target.size - current.size).LengthSq() > 0.0001f)
            {
                drag->Apply(slot->layout, mouse);
                Changed();
                boxes.clear();
                Collect(boxes, hud.slots, root);
            }
        }
    }

    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) drag.reset();

    auto* draw = ImGui::GetBackgroundDrawList();
    constexpr auto mint = IM_COL32(100,245,201,255);
    constexpr auto blue = IM_COL32(138,199,255,215);
    auto render = [&](const Box& box, bool active) {
        const auto& r = box.rect;
        const auto a = toTool(r.pos), b = toTool(r.pos + r.size);
        draw->AddRectFilled(a,b,active ? IM_COL32(39,195,159,58) : IM_COL32(57,132,202,26),3);
        draw->AddRect(a,b,active ? mint : blue,3.f,active ? 2.f : 1.f);
        const auto& slice = box.slot->nineSlice;
        if (active && box.slot->type == HudSlotType::Image && slice.enabled &&
            box.slot->texture == measuredTexture && slice.Fits(sourceWidth, sourceHeight))
        {
            constexpr auto gold = IM_COL32(255,206,104,220);
            const float sx = std::min(slice.cornerScale, r.size.x / std::max(1, slice.left + slice.right));
            const float sy = std::min(slice.cornerScale, r.size.y / std::max(1, slice.top + slice.bottom));
            for (float x : {a.x + slice.left * sx * scale, b.x - slice.right * sx * scale})
                draw->AddLine({x,a.y}, {x,b.y}, gold);
            for (float y : {a.y + slice.top * sy * scale, b.y - slice.bottom * sy * scale})
                draw->AddLine({a.x,y}, {b.x,y}, gold);
        }
        if (active && box.slot->type == HudSlotType::MessageBox)
        {
            const auto& style = box.slot->message;
            const auto origin = r.pos + style.start + style.textOffset;
            const auto end = r.pos + r.size - style.end + style.textOffset;
            if (end.x > origin.x && end.y > origin.y)
                draw->AddRect(toTool(origin), toTool(end), IM_COL32(255,206,104,210));
        }
        if (showNames || active)
        {
            std::string label = box.slot->id;
            if (box.slot->type == HudSlotType::Image) label += "  [" + std::to_string(box.slot->drawOrder) + "]";
            if (active) label += "   " + std::to_string(int(r.size.x)) + " x " + std::to_string(int(r.size.y));
            const auto size = ImGui::CalcTextSize(label.c_str());
            const float top = a.y >= size.y+6 ? a.y-size.y-5 : a.y+2;
            draw->AddRectFilled({a.x,top},{a.x+size.x+10,top+size.y+4},IM_COL32(12,23,34,225),3);
            draw->AddText({a.x+5,top+2},active ? mint : blue,label.c_str());
        }
        if (active) handles([&](int h, int v) {
            auto p = toTool(Handle(r,h,v));
            draw->AddRectFilled({p.x-5,p.y-5},{p.x+5,p.y+5},IM_COL32(12,23,34,255));
            draw->AddRectFilled({p.x-4,p.y-4},{p.x+4,p.y+4},mint);
        });
    };
    const Box* active = nullptr;
    for (const auto& box : boxes)
    {
        if (box.slot->id == selected) active = &box;
        else render(box,false);
    }
    if (active) render(*active,true);
}
} // namespace toy::kit
