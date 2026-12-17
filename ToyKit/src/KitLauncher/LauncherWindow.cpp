#include "Input/Shortcuts.h"
#include "LauncherWindow.h"
#include "../KitDeveloper/ImeOverlay.h"
#include "SettingsPanel.h"

#if defined(__APPLE__)
#include "MacWindow.h"
#endif

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <iostream>
#include <optional>
#include <string>

namespace toy::launcher
{
namespace
{

constexpr const char* FONT_PATH = "ToyKit/Assets/Font/rounded-mplus-1c-bold.ttf";
constexpr float FONT_SIZE = 18.0f;
constexpr int WINDOW_WIDTH = 820;
constexpr int WINDOW_HEIGHT = 640;
constexpr float WINDOW_OPACITY = 0.85f;

// SDL と ImGui の初期化と後始末
class GuiWindow
{
public:
    GuiWindow() = default;
    GuiWindow(const GuiWindow&) = delete;
    GuiWindow& operator=(const GuiWindow&) = delete;

    ~GuiWindow()
    {
        // 起動に失敗した場合も、初期化できたリソースだけを依存関係の逆順に解放する。
        if (mBackendInitialized)
        {
            ImGui_ImplSDLRenderer3_Shutdown();
            ImGui_ImplSDL3_Shutdown();
        }
        if (mImGuiCreated)
        {
            ImGui::DestroyContext();
        }
        if (mRenderer)
        {
            SDL_DestroyRenderer(mRenderer);
        }
        if (mWindow)
        {
            SDL_DestroyWindow(mWindow);
        }
        if (mSdlInitialized)
        {
            SDL_Quit();
        }
    }

    bool Initialize(const char* title)
    {
        ImeOverlay::SetHint();
        mSdlInitialized = SDL_Init(SDL_INIT_VIDEO);
        if (!mSdlInitialized)
        {
            return false;
        }

        const float contentScale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
        const float scale = contentScale > 0.0f ? contentScale : 1.0f;

        SDL_WindowFlags windowFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN |
                                      SDL_WINDOW_TRANSPARENT | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#ifdef __linux__
        // COSMIC に縮められないよう固定サイズで作成し、表示後にリサイズ可にする
        // (Plasma では後から切り替えると閉じるボタンが消えるので COSMIC のみ)
        const char* desktop = SDL_getenv("XDG_CURRENT_DESKTOP");
        if (desktop && SDL_strstr(desktop, "COSMIC"))
        {
            windowFlags &= ~SDL_WINDOW_RESIZABLE;
            mFramesUntilResizable = 2;
        }
#endif

        mWindow = SDL_CreateWindow(
            title,
            static_cast<int>(WINDOW_WIDTH * scale),
            static_cast<int>(WINDOW_HEIGHT * scale),
            windowFlags);
        if (!mWindow)
        {
            return false;
        }

        mRenderer = SDL_CreateRenderer(mWindow, nullptr);
        if (!mRenderer)
        {
            return false;
        }

#if defined(__APPLE__)
        ApplyMacTitleBarStyle(mWindow);
#endif

        SDL_SetRenderVSync(mRenderer, 1);
        SDL_ShowWindow(mWindow);

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        mImGuiCreated = true;

        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;

        ImGui::StyleColorsDark();
        ImGuiStyle& style = ImGui::GetStyle();
        style.Colors[ImGuiCol_WindowBg] =
            ImVec4(15 / 255.0f, 15 / 255.0f, 15 / 255.0f, WINDOW_OPACITY);
        style.Colors[ImGuiCol_Text] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
        style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.5f, 0.5f, 0.5f, 1.0f);
        style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.5f);
        style.ScaleAllSizes(scale);
        style.FontSizeBase = FONT_SIZE;
        style.FontScaleDpi = scale;

        if (!SDL_GetPathInfo(FONT_PATH, nullptr) ||
            !io.Fonts->AddFontFromFileTTF(FONT_PATH, FONT_SIZE))
        {
            std::cerr << "[Launch] Font not found: " << FONT_PATH << '\n';
            io.Fonts->AddFontDefault();
        }

        if (!ImGui_ImplSDL3_InitForSDLRenderer(mWindow, mRenderer))
        {
            return false;
        }
        if (!ImGui_ImplSDLRenderer3_Init(mRenderer))
        {
            ImGui_ImplSDL3_Shutdown();
            return false;
        }
        mBackendInitialized = true;
        mIme.Install(mWindow);
        return true;
    }

    void ProcessEvent(const SDL_Event& event)
    {
        ImGui_ImplSDL3_ProcessEvent(&event);
        mIme.ProcessEvent(event);
    }

    void BeginFrame()
    {
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
    }

    void EndFrame()
    {
        const ImGuiIO& io = ImGui::GetIO();
        mIme.Draw();
        ImGui::Render();
        SDL_SetRenderScale(mRenderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        // 透明でクリアし、ImGui の背景色だけを半透明で重ねる
        SDL_SetRenderDrawColorFloat(mRenderer, 0.0f, 0.0f, 0.0f, 0.0f);
        SDL_RenderClear(mRenderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), mRenderer);
        SDL_RenderPresent(mRenderer);

        if (mFramesUntilResizable > 0 && --mFramesUntilResizable == 0)
        {
            SDL_SetWindowResizable(mWindow, true);
        }
    }

    // タイトルバーに隠れる高さ
    float TopInset() const
    {
#if defined(__APPLE__)
        return GetMacTitleBarHeight(mWindow);
#else
        return 0.0f;
#endif
    }

private:
    ImeOverlay mIme;
    SDL_Window* mWindow       { nullptr };
    SDL_Renderer* mRenderer   { nullptr };
    bool mSdlInitialized      { false };
    bool mImGuiCreated        { false };
    bool mBackendInitialized  { false };
    int mFramesUntilResizable { 0 }; // 0 より大きい間はリサイズ不可 (起動直後のみ)
};

constexpr const char* UNSAVED_POPUP = "未保存の設定";

struct LauncherState
{
    std::optional<SettingsPage> page; // 開いている設定ページ (無ければゲーム一覧)
    int selected          { 0 };
    bool scrollToSelected { true };

    // この操作は、未保存の設定があれば確認してから行う
    int launchRequest { -1 };
    bool exitRequest  { false };
};

void HandleListKeys(std::span<const GameRow> labels, LauncherState& state)
{
    const int count = static_cast<int>(labels.size());
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    {
        state.exitRequest = true;
    }
    if (count == 0)
    {
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
    {
        state.selected = (state.selected + count - 1) % count;
        state.scrollToSelected = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
    {
        state.selected = (state.selected + 1) % count;
        state.scrollToSelected = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
        ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
    {
        state.launchRequest = state.selected;
    }
}

void DrawGameList(std::span<const GameRow> labels, LauncherState& state)
{
    ImGui::BeginChild("games", ImVec2(0.0f, -ImGui::GetTextLineHeightWithSpacing()),
                      ImGuiChildFlags_Borders);
    const float rowHeight = ImGui::GetFrameHeight() * 1.2f;
    for (int row = 0; row < static_cast<int>(labels.size()); ++row)
    {
        ImGui::PushID(row);
        const auto& game = labels[row];
        const auto pos = ImGui::GetCursorScreenPos();
        const float width = ImGui::GetContentRegionAvail().x;
        if (ImGui::Selectable("##game", row == state.selected, 0, ImVec2(0.0f, rowHeight)))
        {
            state.selected = row;
            state.launchRequest = row;
        }
        // 行全体を一つの選択項目に保ち、長いタイトルはバッジの手前で切る。
        auto* draw = ImGui::GetWindowDrawList();
        const float pad = ImGui::GetStyle().FramePadding.x * 2;
        const float y = pos.y + (rowHeight - ImGui::GetTextLineHeight()) * .5f;
        float right = pos.x + width - pad;
        if (game.badge)
        {
            const float left = right - ImGui::CalcTextSize(game.badge).x - pad * 2;
            draw->AddRectFilled({left, y - 2}, {right, y + ImGui::GetTextLineHeight() + 2},
                                IM_COL32(25, 72, 66, 255), rowHeight * .2f);
            draw->AddText({left + pad, y}, IM_COL32(139, 239, 208, 255), game.badge);
            right = left - pad;
        }
        draw->PushClipRect(pos, {right, pos.y + rowHeight}, true);
        draw->AddText({pos.x + pad, y}, ImGui::GetColorU32(ImGuiCol_Text), game.label);
        draw->PopClipRect();
        if (row == state.selected && state.scrollToSelected)
        {
            ImGui::SetScrollHereY();
            state.scrollToSelected = false;
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::TextDisabled("クリックで起動   上下: 選択   Enter: 起動   Esc: 終了");
}

const char* PageTitle(SettingsPage page)
{
    switch (page)
    {
    case SettingsPage::Application: return "Application";
    case SettingsPage::Renderer: return "Renderer";
    case SettingsPage::Input: break;
    }
    return "InputConfig";
}

void DrawMenu(std::span<const ToolRow> tools, int firstToolRow,
              LauncherState& state, const SettingsPanel& settings)
{
    ImGui::BeginChild("menu", ImVec2(ImGui::GetFontSize() * 11.5f, 0.0f), ImGuiChildFlags_Borders);
    const float rowHeight = ImGui::GetFrameHeight();
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));

    if (ImGui::Selectable("ゲーム", !state.page, 0, ImVec2(0.0f, rowHeight)))
    {
        state.page.reset();
        state.scrollToSelected = true;
    }

    if (!tools.empty())
    {
        ImGui::Spacing();
        ImGui::TextDisabled("ToyLib Studio");
        ImGui::Indent();
        for (int i = 0; i < static_cast<int>(tools.size()); ++i)
        {
            if (i > 0 && tools[i].separatorBefore) ImGui::Separator();
            if (ImGui::Selectable(tools[i].label, false, 0, ImVec2(0.0f, rowHeight)))
            {
                state.launchRequest = firstToolRow + i;
            }
        }
        ImGui::Unindent();
    }

    ImGui::Spacing();
    ImGui::TextDisabled("設定");
    ImGui::Indent();
    for (const SettingsPage page :
         {SettingsPage::Application, SettingsPage::Renderer, SettingsPage::Input})
    {
        // 未保存の変更があるページには * を付ける (### より後ろが ID)
        const std::string label = std::string(PageTitle(page)) +
            (settings.IsDirty(page) ? " *" : "") + "###" + PageTitle(page);
        if (ImGui::Selectable(label.c_str(), state.page == page, 0, ImVec2(0.0f, rowHeight)))
        {
            state.page = page;
        }
    }
    ImGui::Unindent();

    ImGui::PopStyleVar();
    ImGui::EndChild();
}

// 未保存の設定を残したまま起動・終了しようとしたときの確認
// 続けてよくなったら true
bool ConfirmUnsaved(LauncherState& state, SettingsPanel& settings)
{
    if (!ImGui::IsPopupOpen(UNSAVED_POPUP))
    {
        ImGui::OpenPopup(UNSAVED_POPUP);
    }

    ImGui::SetNextWindowPos(
        ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(
            UNSAVED_POPUP, nullptr,
            ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoSavedSettings))
    {
        return false;
    }

    const bool exiting = state.exitRequest;
    ImGui::TextUnformatted("保存していない設定があります。");
    ImGui::Spacing();

    const ImVec2 buttonSize(ImGui::GetFontSize() * 8.0f, 0.0f);
    bool proceed = false;
    bool close = false;

    if (ImGui::Button(exiting ? "保存して終了" : "保存して起動", buttonSize))
    {
        SettingsPage failed{};
        proceed = settings.SaveAll(failed);
        if (!proceed)
        {
            // エラーを表示しているページへ移る
            state.page = failed;
            state.launchRequest = -1;
            state.exitRequest = false;
        }
        close = true;
    }
    ImGui::SameLine();
    if (ImGui::Button(exiting ? "破棄して終了" : "破棄して起動", buttonSize))
    {
        proceed = true;
        close = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("キャンセル", buttonSize) ||
        (!ImGui::IsWindowAppearing() && ImGui::IsKeyPressed(ImGuiKey_Escape, false)))
    {
        state.launchRequest = -1;
        state.exitRequest = false;
        close = true;
    }

    if (close)
    {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    return proceed;
}

void DrawLauncher(std::span<const GameRow> labels, std::span<const ToolRow> tools,
                  LauncherState& state, SettingsPanel& settings, float topInset)
{
    // 確認を出している間と、入力欄やコンボを操作している間は、キー操作を横取りしない
    if (state.launchRequest < 0 && !state.exitRequest)
    {
        if (!state.page)
        {
            HandleListKeys(labels, state);
        }
        else if (!ImGui::IsAnyItemActive() &&
                 !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) &&
                 ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            state.page.reset();
            state.scrollToSelected = true;
        }
    }

    // 背景はタイトルバーの下まで塗り、中身はその下から並べる
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + topInset);

    DrawMenu(tools, static_cast<int>(labels.size()), state, settings);
    ImGui::SameLine();

    ImGui::BeginChild("content");
    ImGui::AlignTextToFramePadding();
    if (state.page)
    {
        ImGui::TextUnformatted(PageTitle(*state.page));
        settings.Draw(*state.page);
    }
    else
    {
        ImGui::TextUnformatted("ゲームを選択");
        DrawGameList(labels, state);
    }
    ImGui::EndChild();
}

} // namespace

int RunLauncherWindow(std::span<const GameRow> labels, std::span<const ToolRow> tools,
                      int selected, bool& cancelled, const char* title)
{
    GuiWindow window;
    if (!window.Initialize(title))
    {
        std::cerr << "[Launch] " << SDL_GetError() << '\n';
        return -1;
    }

    LauncherState state;
    state.selected = selected;
    SettingsPanel settings;
    int result = -1;

    // 入力の直後は数フレーム描き、何も無い間はイベントを待つ
    int framesToRender = 3;

    while (!cancelled && result < 0)
    {
        SDL_Event event;
        bool hasEvent = framesToRender > 0
            ? SDL_PollEvent(&event)
            : SDL_WaitEventTimeout(&event, 500);
        while (hasEvent)
        {
            window.ProcessEvent(event);
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
                toy::IsQuitShortcut(event))
            {
                state.exitRequest = true;
                state.launchRequest = -1;
            }
            framesToRender = 3;
            hasEvent = SDL_PollEvent(&event);
        }
        if (framesToRender > 0)
        {
            --framesToRender;
        }

        window.BeginFrame();

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGui::Begin("Launcher", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoSavedSettings);

        DrawLauncher(labels, tools, state, settings, window.TopInset());

        if (state.launchRequest >= 0 || state.exitRequest)
        {
            if (!settings.HasUnsaved() || ConfirmUnsaved(state, settings))
            {
                cancelled = state.exitRequest;
                result = state.exitRequest ? -1 : state.launchRequest;
            }
            // 確認の表示が遅れないように、描き続ける
            framesToRender = 3;
        }

        ImGui::End();
        window.EndFrame();
    }

    return result;
}

} // namespace toy::launcher
