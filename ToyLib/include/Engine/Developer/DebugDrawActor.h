#pragma once

#include "Engine/Core/Actor.h"

namespace toy
{

// デバッグ用の線分をシーンに描画するための Actor。描画項目の収集は DebugDrawComponent が担当する。
class DebugDrawActor : public Actor
{
public:
    explicit DebugDrawActor(Application* app);
};

} // namespace toy
