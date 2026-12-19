#pragma once
#include "Engine/Core/Application.h"
#include "Audio/AudioSystem.h"

namespace toy::kit {
inline void PlaySE(toy::Application* app, const std::string& mount, const std::string& path, SoundParams params = {})
{
    if (app && app->GetAudioSystem()) app->GetAudioSystem()->PlaySE(mount, path, params);
}
} // namespace toy::kit
