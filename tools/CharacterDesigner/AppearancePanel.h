#pragma once

#include "Project.h"
#include "ToyLib.h"
#include "Asset/Audio/SoundEffect.h"
#include "Graphics/Billboard/TextBillboardComponent.h"
#include "Graphics/Sprite/GroundConformSpriteComponent.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <algorithm>
#include <cctype>
#include <filesystem>

namespace character_designer {

class AppearancePanel
{
public:
    explicit AppearancePanel(toy::Application& app) : assets(*app.GetAssetManager())
    {
        board = app.CreateActor<toy::Actor>()->CreateComponent<toy::TextBillboardComponent>(101);
        board->SetScale(.01f);
        board->SetVisible(false);
        marker = app.CreateActor<toy::Actor>()->CreateComponent<toy::GroundConformSpriteComponent>();
        marker->SetSize(5, 5);
        marker->SetBlendAdd(false);
        marker->SetGroundLift(.2f);
        marker->SetVisible(false);
        Scan();
    }

    ~AppearancePanel() { StopPreview(); }
    AppearancePanel(const AppearancePanel&) = delete;
    AppearancePanel& operator=(const AppearancePanel&) = delete;

    void RemoveActors()
    {
        board->GetOwner()->DestroyActor();
        marker->GetOwner()->DestroyActor();
    }

    void Draw(Character& c)
    {
        auto& look = c.appearance;
        if (ImGui::Button("Refresh assets")) Scan();
        ImGui::TextWrapped("Assets 内の素材を選びます。None で設定を解除できます。");
        ImGui::SeparatorText("Sound");
        soundPanelVisible = true;
        if (Pick("Footstep WAV", c.footstepSound, sounds)) StopPreview();
        ImGui::BeginDisabled(c.footstepSound.empty());
        int volume = static_cast<int>(c.footstepVolume * 100.f + .5f);
        if (ImGui::SliderInt("Footstep Volume", &volume, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp))
        {
            c.footstepVolume = volume / 100.f;
            if (previewSource) SetPreviewVolume(c.footstepVolume);
        }
        if (ImGui::Button(previewSource ? "Stop##Footstep" : "Preview##Footstep"))
        {
            if (previewSource) StopPreview();
            else StartPreview(c);
        }
        ImGui::EndDisabled();
        if (previewFailed) ImGui::TextWrapped("足音を再生できません。WAV ファイルと音声出力を確認してください。");
        ImGui::SeparatorText("Name board");
        if (Pick("Font", look.font, fonts)) dirty = true;
        ImGui::BeginDisabled(look.font.empty());
        ImGui::InputText("Name", &c.name);
        if (ImGui::SliderInt("Font size", &look.fontSize, 1, 256, "%d", ImGuiSliderFlags_AlwaysClamp))
            dirty = true;
        ImGui::SliderFloat("Height", &look.nameHeight, -5, 30, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::Checkbox("Use Scene Settings", &look.useSceneNameBoard);
        if (look.useSceneNameBoard)
            ImGui::TextWrapped("ゲームではシーンの表示距離を使用します。ここでは距離制限なしで表示します。");
        ImGui::BeginDisabled(look.useSceneNameBoard);
        ImGui::DragFloat("Max Distance", &look.nameMaxDistance, 0.1f, 0, 1000, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::BeginDisabled(look.nameMaxDistance <= 0);
        ImGui::DragFloat("Fade Distance", &look.nameFadeDistance, 0.1f, 0, 1000, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::EndDisabled();
        ImGui::TextWrapped("最大距離が 0 なら常時表示。最大距離の手前から指定した幅でフェードします。");
        ImGui::EndDisabled();
        if (ImGui::ColorEdit3("Color", look.nameColor.data())) dirty = true;
        if (c.hasCombat) ImGui::Checkbox("Show HP", &look.showHpOnNameBoard);
        ImGui::EndDisabled();
        if (!look.font.empty() && c.name.empty()) ImGui::TextWrapped("名前を入力すると表示されます。");

        ImGui::SeparatorText("Lock-on");
        ImGui::TextWrapped("Candidate は選択候補、Locked はロックオン中に足元に表示する画像です。");
        if (Pick("Candidate", look.candidateTexture, images)) { preview = 1; dirty = true; }
        if (Pick("Locked", look.lockedTexture, images)) { preview = 2; dirty = true; }
        ImGui::TextWrapped("プレビューだけに表示するマークを選びます。");
        if (ImGui::Combo("Preview", &preview, "Off\0Candidate\0Locked\0")) dirty = true;
        if (!dirty && !warning.empty()) ImGui::TextWrapped("%s", warning.c_str());
    }

    void Reload() { StopPreview(); dirty = true; }

    void Update(const Character& c, bool visible)
    {
        if (!visible || !soundPanelVisible) StopPreview();
        soundPanelVisible = false;
        const auto& look = c.appearance;
        if (dirty)
        {
            warning.clear();
            board->SetFont(look.font.empty() ? nullptr : assets.GetFont(look.font, look.fontSize));
            if (!look.font.empty() && !board->GetFont()) warning = "フォントを読み込めません。";
            const auto& rgb = look.nameColor;
            board->SetColor(Vector3(rgb[0], rgb[1], rgb[2]));
            const auto& path = preview == 1 ? look.candidateTexture : look.lockedTexture;
            marker->SetTexture(!preview || path.empty() ? nullptr : assets.GetTexture(path));
            if (preview && !path.empty() && !marker->GetTexture()) warning += "画像を読み込めません。";
            dirty = false;
        }
        std::string text = c.name;
        if (!text.empty() && c.hasCombat && look.showHpOnNameBoard)
            text += "  HP " + std::to_string(c.hp) + "/" + std::to_string(c.hp);
        board->SetDistanceFade(look.useSceneNameBoard ? 0.f : look.nameMaxDistance, look.nameFadeDistance);
        board->SetText(text);
        board->GetOwner()->SetPosition(Vector3(0, look.nameHeight, 0));
        board->SetVisible(visible && board->GetFont() && !text.empty());
        marker->SetVisible(visible && marker->GetTexture());
    }

private:
    void SetPreviewVolume(float volume)
    {
        alSourcef(previewSource, AL_GAIN, volume);
    }

    void StartPreview(const Character& c)
    {
        previewFailed = true;
        if (!alcGetCurrentContext()) return;
        auto sound = assets.GetSoundEffect(c.footstepSound);
        if (!sound || !sound->GetBuffer()) return;

        alGenSources(1, &previewSource);
        if (!previewSource) return;
        // カメラの位置にかかわらず、設定した音量で試聴する。
        alSourcei(previewSource, AL_SOURCE_RELATIVE, AL_TRUE);
        alSourcei(previewSource, AL_BUFFER, sound->GetBuffer());
        alSourcei(previewSource, AL_LOOPING, AL_TRUE);
        SetPreviewVolume(c.footstepVolume);
        alSourcePlay(previewSource);
        ALint state = 0;
        alGetSourcei(previewSource, AL_SOURCE_STATE, &state);
        if (state != AL_PLAYING) StopPreview();
        previewFailed = state != AL_PLAYING;
    }

    void StopPreview()
    {
        previewFailed = false;
        if (!previewSource) return;
        alSourceStop(previewSource);
        alDeleteSources(1, &previewSource);
        previewSource = 0;
    }

    void Scan()
    {
        namespace fs = std::filesystem;
        fonts.clear();
        images.clear();
        sounds.clear();
        const auto base = assets.GetAssetsPath();
        const fs::path root = std::u8string(base.begin(), base.end());
        std::error_code ec;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
             !ec && it != end; it.increment(ec))
        {
            if (!it->is_regular_file(ec)) continue;
            auto ext = it->path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char ch) { return std::tolower(ch); });
            const auto path = it->path().lexically_relative(root).generic_u8string();
            if (ext == ".ttf" || ext == ".otf" || ext == ".ttc")
                fonts.emplace_back(reinterpret_cast<const char*>(path.data()), path.size());
            if (ext == ".wav")
                sounds.emplace_back(reinterpret_cast<const char*>(path.data()), path.size());
            if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp")
                images.emplace_back(reinterpret_cast<const char*>(path.data()), path.size());
        }
        std::sort(fonts.begin(), fonts.end());
        std::sort(sounds.begin(), sounds.end());
        std::sort(images.begin(), images.end());
        dirty = true;
    }

    static bool Pick(const char* label, std::string& value, const std::vector<std::string>& paths)
    {
        bool changed = false;
        if (ImGui::BeginCombo(label, value.empty() ? "None" : value.c_str()))
        {
            if (ImGui::Selectable("None", value.empty())) { value.clear(); changed = true; }
            for (const auto& path : paths)
            {
                if (ImGui::Selectable(path.c_str(), path == value)) { value = path; changed = true; }
                if (path == value) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        if (!value.empty() && !std::binary_search(paths.begin(), paths.end(), value))
            ImGui::TextWrapped("素材一覧にありません。%s", value.c_str());
        return changed;
    }

    toy::AssetManager& assets;
    ALuint previewSource = 0;
    bool soundPanelVisible = false;
    bool previewFailed = false;
    toy::TextBillboardComponent* board;
    toy::GroundConformSpriteComponent* marker;
    std::vector<std::string> fonts, images, sounds;
    int preview = 0;
    bool dirty = true;
    std::string warning;
};

} // namespace character_designer
