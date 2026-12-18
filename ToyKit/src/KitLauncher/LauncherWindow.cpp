#include "Utils/Log.h"
#include "Input/Shortcuts.h"
#include "LauncherWindow.h"
#include "ActiveGames.h"
#include <algorithm>
#include "../KitDeveloper/ImeOverlay.h"
#include "SettingsPanel.h"

#if defined(__APPLE__)
#include "MacWindow.h"
#endif

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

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
            toy::LogWarn("[Launch] Font not found: %s", FONT_PATH);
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

enum class Category { Games, Studio, Build, Settings };

const std::filesystem::path gameDir = "Game";

struct LauncherState
{
    Category category { Category::Games };
    SettingsPage page { SettingsPage::Application };
    std::span<const LaunchRow> currentGames;
    std::vector<std::string> pending;
    ActiveGames build;
    const bool hasSource { ActiveGames::HasSource(gameDir) };
    bool buildLoaded { false };
    bool saveFailed { false };
    int selectedGame { 0 };
    int selectedTool { 0 };
    bool scrollToSelected { true };

    // この操作は、未保存の設定があれば確認してから行う
    LaunchRequest launchRequest;
    bool exitRequest  { false };

    void SelectCategory(Category id)
    {
        if (hasSource && (id == Category::Build || id == Category::Games))
        {
            buildLoaded = build.Load(gameDir);
            saveFailed = false;
            pending.clear();
            if (id == Category::Games && buildLoaded) pending = build.Pending(currentGames);
        }
        category = id;
        scrollToSelected = true;
    }
};

void HandleListKeys(int count, int offset, int& selected, LauncherState& state)
{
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
        selected = (selected + count - 1) % count;
        state.scrollToSelected = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
    {
        selected = (selected + 1) % count;
        state.scrollToSelected = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
        ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
    {
        state.launchRequest = {offset + selected};
    }
}

void DrawLaunchList(std::span<const LaunchRow> labels, int offset, int& selected, LauncherState& state)
{
    ImGui::BeginChild(state.category == Category::Games ? "games" : "tools", ImVec2(0.0f, -ImGui::GetTextLineHeightWithSpacing()),
                      ImGuiChildFlags_Borders);
    const bool games = state.category == Category::Games;
    if (!games && labels.empty()) ImGui::TextDisabled("起動できる項目がありません");
    const float rowHeight = ImGui::GetFrameHeight() * 1.45f;
    // 起動可能な行の番号はそのまま保ち、次回追加分は表示だけ行う。
    const int available = static_cast<int>(labels.size());
    const int total = available + (games ? static_cast<int>(state.pending.size()) : 0);
    for (int row = 0; row < total; ++row)
    {
        ImGui::PushID(row);
        const bool pending = row >= available;
        const auto item = pending ? LaunchRow{{}, state.pending[row - available].c_str()} : labels[row];
        const bool sandbox = pending ? state.build.sandbox.contains(state.pending[row - available]) : item.sandbox;
        if (row > 0 && item.separatorBefore) ImGui::Separator();
        const auto pos = ImGui::GetCursorScreenPos();
        const float width = ImGui::GetContentRegionAvail().x;
        const bool buttons = games && !pending;
        const float gap = ImGui::GetStyle().ItemSpacing.x;
        const float buttonWidth = ImGui::GetFontSize() * 2.6f;
        // VK 専用の行も GL 列を空け、バッジと選択背景の右端を揃える。
        const float titleWidth = buttons ? std::max(1.f, width - (OpenGLEnabled ? 2 : 1) * (buttonWidth + gap)) : width;
        if (pending)
            ImGui::Dummy({width, rowHeight});
        else if (ImGui::Selectable("##item", row == selected, 0, ImVec2(titleWidth, rowHeight)))
        {
            selected = row;
            state.launchRequest = {offset + row};
        }
        // タイトル選択とボタンの当たり判定を分ける。VK は常に右端。
        if (buttons)
        {
            const auto launch = [&](const char* label, RenderBackendType backend, const char* hint)
            {
                ImGui::SameLine(0.f, OpenGLEnabled && item.vulkanOnly ? buttonWidth + 2 * gap : gap);
                ImGui::SetCursorScreenPos({ImGui::GetCursorScreenPos().x,
                                           pos.y + (rowHeight - ImGui::GetFrameHeight()) * .5f});
                if (ImGui::Button(label, {buttonWidth, 0.f}))
                {
                    selected = row;
                    state.launchRequest = {offset + row, backend};
                }
                ImGui::SetItemTooltip("%s", hint);
            };
            if (OpenGLEnabled && !item.vulkanOnly) launch("GL", RenderBackendType::OpenGL, "今回だけ OpenGL で起動");
            launch("VK", RenderBackendType::Vulkan, !OpenGLEnabled || item.vulkanOnly ? "Vulkan 専用" : "今回だけ Vulkan で起動");
        }
        auto* draw = ImGui::GetWindowDrawList();
        const float pad = ImGui::GetStyle().FramePadding.x * 2;
        const float y = pos.y + (rowHeight - ImGui::GetTextLineHeight()) * .5f;
        float right = pos.x + titleWidth - pad;
        const auto drawBadge = [&](const char* text, ImU32 background, ImU32 foreground)
        {
            if (!text) return;
            const float left = right - ImGui::CalcTextSize(text).x - pad * 2;
            if (left < pos.x + pad + ImGui::GetFontSize() * 3) return;
            draw->AddRectFilled({left, y - 2}, {right, y + ImGui::GetTextLineHeight() + 2},
                                background, rowHeight * .2f);
            draw->AddText({left + pad, y}, foreground, text);
            right = left - pad;
        };
        if (pending)
            drawBadge("次回ビルド", IM_COL32(60, 64, 74, 255), IM_COL32(193, 199, 210, 255));
        if (sandbox)
            drawBadge("Sandbox", IM_COL32(96, 53, 21, 255), IM_COL32(255, 189, 116, 255));
        drawBadge(item.badge, IM_COL32(25, 72, 66, 255), IM_COL32(139, 239, 208, 255));
        drawBadge(item.frameworkBadge, IM_COL32(55, 46, 105, 255), IM_COL32(209, 201, 255, 255));
        draw->PushClipRect(pos, {right, pos.y + rowHeight}, true);
        draw->AddText({pos.x + pad, y}, ImGui::GetColorU32(pending ? ImGuiCol_TextDisabled : ImGuiCol_Text), item.label);
        draw->PopClipRect();
        if (!pending && row == selected && state.scrollToSelected)
        {
            ImGui::SetScrollHereY();
            state.scrollToSelected = false;
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    if (games && !state.pending.empty())
        ImGui::TextDisabled("グレーのゲームは再ビルド後に起動できます。");
    else if (games)
        ImGui::TextDisabled(OpenGLEnabled ? "タイトル・Enter で通常起動   GL / VK で今回の描画 API を指定"
                                          : "タイトル・Enter・VK で Vulkan 起動");
    else
        ImGui::TextDisabled("クリックで起動   上下: 選択   Enter: 起動   Esc: 終了");
}

void DrawMenu(LauncherState& state, bool unsaved)
{
    ImGui::BeginChild("menu", ImVec2(ImGui::GetFontSize() * 9.5f, 0.0f), ImGuiChildFlags_Borders);
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.1f, 0.5f));
    const auto category = [&](Category id, const char* label)
    {
        if (ImGui::Selectable(label, state.category == id, 0, {0, ImGui::GetFrameHeight() * 1.6f}))
        {
            state.SelectCategory(id);
        }
    };
    category(Category::Games, "ゲーム");
    category(Category::Studio, "ToyLib Studio");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    if (state.hasSource) category(Category::Build, "次回のビルド");
    category(Category::Settings, unsaved ? "設定 *###settings" : "設定###settings");
    ImGui::PopStyleVar();
    ImGui::EndChild();
}

void DrawBuildSelection(LauncherState& state, std::span<const LaunchRow> labels)
{
    auto& build = state.build;
    ImGui::TextUnformatted("次回ビルドするゲーム");
    if (!state.buildLoaded)
    {
        if (!build.duplicate.empty())
            ImGui::TextWrapped("Game と Sandbox で ID が重複しています: %s", build.duplicate.c_str());
        else
            ImGui::TextWrapped("ゲーム一覧を読み込めません。ソースと ActiveGames.txt を確認してください。");
        return;
    }
    ImGui::TextDisabled("変更は自動保存されます。IDE で再ビルドすると反映されます。");
    ImGui::TextDisabled("ToyLib Studio のツールは常に含まれます。");
    ImGui::Spacing();
    const auto count = std::count_if(build.games.begin(), build.games.end(),
                                     [](const auto& game) { return game.second; });
    ImGui::AlignTextToFramePadding();
    ImGui::Text("%d / %d 件", static_cast<int>(count), static_cast<int>(build.games.size()));
    ImGui::SameLine();
    const bool selectAll = ImGui::Button("全選択");
    ImGui::SameLine();
    const bool clear = ImGui::Button("全解除");
    bool changed = selectAll || clear;
    ImGui::BeginChild("buildGames", {0, -ImGui::GetFrameHeightWithSpacing()}, ImGuiChildFlags_Borders);
    for (auto& [id, selected] : build.games)
    {
        if (selectAll || clear) selected = selectAll;
        if (ImGui::Checkbox(id.c_str(), &selected)) changed = true;
        if (build.sandbox.contains(id))
        {
            ImGui::SameLine();
            ImGui::TextColored({1, .74f, .45f, 1}, "Sandbox");
        }
        const auto current = std::find_if(labels.begin(), labels.end(),
                                          [&](const auto& row) { return row.id == id; });
        if (selected != (current != labels.end()))
        {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", selected ? "次回追加" : "次回除外");
        }
    }
    ImGui::EndChild();
    if (changed)
    {
        state.saveFailed = !build.Save();
        if (state.saveFailed) state.buildLoaded = build.Load(gameDir);
    }
    if (state.saveFailed)
        ImGui::TextColored({1, .55f, .45f, 1}, "ActiveGames.txt に保存できませんでした。");
    else
        ImGui::TextDisabled("Game/ActiveGames.txt");
}

void DrawSettings(LauncherState& state, SettingsPanel& settings)
{
    const float width = (ImGui::GetContentRegionAvail().x - 2 * ImGui::GetStyle().ItemSpacing.x) / 3;
    const auto tab = [&](SettingsPage page, const char* name)
    {
        const std::string label = std::string(name) + (settings.IsDirty(page) ? " *" : "") + "###" + name;
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(
            state.page == page ? ImGuiCol_HeaderActive : ImGuiCol_FrameBg));
        if (ImGui::Button(label.c_str(), {width, ImGui::GetFrameHeight() * 1.35f}))
            state.page = page;
        ImGui::PopStyleColor();
    };
    tab(SettingsPage::Application, "アプリケーション");
    ImGui::SameLine();
    tab(SettingsPage::Renderer, "描画");
    ImGui::SameLine();
    tab(SettingsPage::Input, "入力");
    settings.Draw(state.page);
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
            state.category = Category::Settings;
            state.page = failed;
            state.launchRequest = {};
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
        state.launchRequest = {};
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

void DrawLauncher(std::span<const LaunchRow> labels, std::span<const LaunchRow> tools,
                  LauncherState& state, SettingsPanel& settings, float topInset)
{
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + topInset);
    DrawMenu(state, settings.HasUnsaved());
    ImGui::SameLine();
    ImGui::BeginChild("content");
    const bool canNavigate = state.launchRequest.row < 0 && !state.exitRequest &&
        !ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup);
    if (state.category == Category::Settings || state.category == Category::Build)
    {
        if (state.category == Category::Build) DrawBuildSelection(state, labels);
        else DrawSettings(state, settings);
        if (canNavigate && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            state.SelectCategory(Category::Games);
        }
    }
    else
    {
        const bool studio = state.category == Category::Studio;
        const auto rows = studio ? tools : labels;
        const int offset = studio ? static_cast<int>(labels.size()) : 0;
        int& selected = studio ? state.selectedTool : state.selectedGame;
        if (canNavigate) HandleListKeys(static_cast<int>(rows.size()), offset, selected, state);
        if (!studio && rows.empty() && state.pending.empty())
        {
            ImGui::Spacing();
            ImGui::TextUnformatted("このビルドにゲームは含まれていません。");
            ImGui::Spacing();
            if (state.hasSource)
            {
                ImGui::TextUnformatted("「次回のビルド」でゲームを選択し、");
                ImGui::TextUnformatted("ランチャーを終了してから再ビルドしてください。");
                ImGui::Spacing();
                if (ImGui::Button("ビルド対象を選択"))
                    state.SelectCategory(Category::Build);
            }
            else
            {
                ImGui::TextDisabled("左の「ToyLib Studio」からツールを起動できます。");
            }
        }
        else
        {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(studio ? "ツールを選択" : rows.empty() ? "次回ビルドするゲーム" : "ゲームを選択");
            DrawLaunchList(rows, offset, selected, state);
        }
    }
    ImGui::EndChild();
}

} // namespace

LaunchRequest RunLauncherWindow(std::span<const LaunchRow> labels, std::span<const LaunchRow> tools,
                      int selected, bool& cancelled, const char* title)
{
    GuiWindow window;
    if (!window.Initialize(title))
    {
        toy::LogError("[Launch] %s", SDL_GetError());
        return {};
    }

    LauncherState state;
    state.currentGames = labels;
    state.SelectCategory(Category::Games);
    state.selectedGame = selected;
    SettingsPanel settings;
    LaunchRequest result;

    // 入力の直後は数フレーム描き、何も無い間はイベントを待つ
    int framesToRender = 3;

    while (!cancelled && result.row < 0)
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
                state.launchRequest = {};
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

        if (state.launchRequest.row >= 0 || state.exitRequest)
        {
            if (!settings.HasUnsaved() || ConfirmUnsaved(state, settings))
            {
                cancelled = state.exitRequest;
                if (!cancelled) result = state.launchRequest;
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
