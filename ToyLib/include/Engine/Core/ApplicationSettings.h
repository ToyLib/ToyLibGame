#pragma once
#include <utility>

namespace toy {

// 既定値と統合する前に debug を developerMode に移す。
// 両方が指定されていれば、重複する項目には developerMode の値を使う。
template<class Json>
void NormalizeApplicationSettings(Json& settings)
{
    if (!settings.contains("debug"))
    {
        return;
    }
    auto mode = settings.at("debug");
    settings.erase("debug");
    if (settings.contains("developerMode"))
    {
        mode.merge_patch(settings.at("developerMode"));
    }
    settings["developerMode"] = std::move(mode);
}

} // namespace toy
