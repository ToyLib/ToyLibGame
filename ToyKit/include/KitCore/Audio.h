#pragma once
#include "Engine/Core/Application.h"
#include "Audio/SoundMixer.h"

namespace toy::kit {
inline void PlaySE(toy::Application* app, const std::string& path, float volume = 1.f)
{
    if (app && app->GetSoundMixer()) app->GetSoundMixer()->PlaySoundEffect2D(path, volume);
}
} // namespace toy::kit
