#pragma once

#include <array>
#include <optional>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace toy { class MessageBoxActor; }

namespace toy::kit {

struct ScenarioRoute
{
    std::string next;
    std::string signal;
};

struct ScenarioCamera
{
    std::string position; // SceneMarker ID
    std::string actor;    // シーンが割り当てる演者 ID
    std::string marker;   // CharacterMarker ID（省略時は演者の原点）
    std::array<float, 3> offset {0.f, 1.4f, 0.f};
    float duration = 0.f;
};

struct ScenarioLine
{
    std::string speaker;
    std::string text;
    std::vector<std::string> choices;
    // 通常行は 1 件、選択肢付きなら表示順に 1 件ずつ。
    std::vector<ScenarioRoute> routes;

    std::optional<ScenarioCamera> camera;
    std::optional<std::string> environment; // 未指定なら前の環境を維持
    std::string Message() const;
};

struct ScenarioDesc
{
    std::string eventID;
    std::string start;
    std::map<std::string, ScenarioLine> lines;
};

ScenarioDesc ParseScenario(const std::string& json);
ScenarioDesc LoadScenario(const std::filesystem::path& file);

// Assets/Studio/Scenarios 以下を再帰的に読み込み、ファイル名と独立した ID で参照する。
class ScenarioCatalog
{
public:
    void Load(const std::filesystem::path& assets);
    const ScenarioDesc& Get(const std::string& eventID) const;

private:
    std::map<std::string, ScenarioDesc> mEntries;
};

// シーンが所有し、再生中は選択肢リストを接続したボックスと共に生存させる。
class ScenarioPlayer
{
public:
    using OnEnd = std::function<void(const std::string&)>;
    using OnCamera = std::function<void(const ScenarioCamera&)>;
    using OnEnvironment = std::function<bool(const std::string&)>;
    void Play(toy::MessageBoxActor& box, ScenarioDesc scenario, OnEnd onEnd,
              OnCamera onCamera = {}, OnEnvironment onEnvironment = {});

private:
    void Show(const std::string& id);
    void Advance(const ScenarioRoute& route);

    ScenarioDesc mScenario;
    toy::MessageBoxActor* mBox = nullptr;
    OnEnd mOnEnd;
    OnCamera mOnCamera;
    OnEnvironment mOnEnvironment;
};

} // namespace toy::kit
