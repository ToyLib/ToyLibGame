#pragma once
#include <string>

namespace toy {
namespace detail { class EffectVoice; }

// 16 bit PCM の WAV を再生用に保持する。バッファは再生側だけが参照する。
class SoundEffect
{
public:
    SoundEffect() = default;
    ~SoundEffect();
    SoundEffect(const SoundEffect&) = delete;
    SoundEffect& operator=(const SoundEffect&) = delete;

    bool Load(const std::string& fileName, class AssetManager* manager);
    void Unload();

private:
    friend class detail::EffectVoice;
    const void* mContext{};
    unsigned mBuffer{};
};

} // namespace toy
