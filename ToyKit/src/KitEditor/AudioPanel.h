#pragma once

#include "KitScene/SceneAudio.h"
#include <vector>

namespace toy { class Application; }

namespace toy::kit {

class AudioPanel
{
public:
    explicit AudioPanel(SceneAudio& audio) : mAudio(audio), bgm(audio.Settings()) {}
    bool Dirty() const { return bgm != mAudio.Settings(); }
    void Draw(Application& app, class SceneFileControls& files);

private:
    void DrawBGM(Application& app);
    SceneAudio& mAudio;
    SceneAudioSettings bgm;
    std::vector<std::string> mTracks;
    bool mPreviewFailed = false;
    std::string mStatus;
};

} // namespace toy::kit
