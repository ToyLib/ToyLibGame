#include "Engine/Developer/DebugDrawActor.h"
#include "Engine/Developer/DebugDrawComponent.h"

namespace toy
{

DebugDrawActor::DebugDrawActor(Application* app)
    : Actor(app)
{
    CreateComponent<DebugDrawComponent>(9999, VisualLayer::Object3D);
}

} // namespace toy
