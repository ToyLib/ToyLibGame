#include "Engine/Developer/DebugDrawActor.h"
#include "Engine/Developer/DebugDrawComponent.h"

namespace toy
{

DebugDrawActor::DebugDrawActor(Application* app)
    : Actor(app)
{
    // デバッグ線を 3D オブジェクトの描画レイヤーに登録する。
    CreateComponent<DebugDrawComponent>(9999, VisualLayer::Object3D);
}

} // namespace toy
