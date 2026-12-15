#pragma once

#include <AL/al.h>

namespace toy::detail {

// リスナー基準の原点に固定し、カメラの移動・回転による定位の変化を防ぐ。
inline void SetSource2D(ALuint source)
{
    alSourcei(source, AL_SOURCE_RELATIVE, AL_TRUE);
    alSource3f(source, AL_POSITION, 0.0f, 0.0f, 0.0f);
    alSourcef(source, AL_ROLLOFF_FACTOR, 0.0f);
}

// 3D 音源はワールド座標で配置し、リスナーとの位置関係を定位に反映する。
inline void SetSource3D(ALuint source, float x, float y, float z)
{
    alSourcei(source, AL_SOURCE_RELATIVE, AL_FALSE);
    alSource3f(source, AL_POSITION, x, y, z);
    alSourcef(source, AL_REFERENCE_DISTANCE, 3.0f);
    alSourcef(source, AL_MAX_DISTANCE, 50.0f);
    alSourcef(source, AL_ROLLOFF_FACTOR, 0.2f);
}

} // namespace toy::detail
