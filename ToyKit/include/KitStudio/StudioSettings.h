#pragma once

#include "KitStudio/StudioPaths.h"
#include "Utils/JsonHelper.h"

namespace toy::kit {

// ゲーム直下の Studio/Settings.json。未知の項目は編集時にも保持する。
class StudioSettings
{
public:
    explicit StudioSettings(const std::filesystem::path& game);
    std::string Value(const char* folder) const;
    void Set(const char* folder, const std::string& value);
    void Reset();
    bool Dirty() const { return data != original; }
    const std::filesystem::path& File() const { return file; }
    AssetManager::Directories Directories() const;
    void Save();

private:
    std::filesystem::path file;
    nlohmann::json original, data;
    bool existed;
};
}
