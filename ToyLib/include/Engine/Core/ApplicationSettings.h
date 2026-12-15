#pragma once
#include <utility>

namespace toy {

// 既定値を重ねる前に旧キーを移行する。同じファイル内では新しい指定を優先する。
template<class Json>
void NormalizeApplicationSettings(Json& settings)
{
    if (!settings.contains("debug")) return;
    auto mode = settings.at("debug");
    settings.erase("debug");
    if (settings.contains("developerMode")) mode.merge_patch(settings.at("developerMode"));
    settings["developerMode"] = std::move(mode);
}

} // namespace toy
