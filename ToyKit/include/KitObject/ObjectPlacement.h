#pragma once

#include "KitObject/ObjectData.h"
#include "KitCore/SceneDesc.h"

namespace toy {
class Actor;
class MeshComponent;
}

namespace toy::kit {

// Object Designer のプレビューとシーン配置で同じ見た目を使う。
void ApplyObjectMesh(MeshComponent& mesh, const ObjectData& data);

// 呼び出し側が所有する Actor に、配置ごとの姿勢と定義のコンポーネントを設定する。
void PlaceObject(Actor& actor, const ObjectData& data, const ScenePlacement& item);

} // namespace toy::kit
