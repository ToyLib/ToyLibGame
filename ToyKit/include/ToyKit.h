#pragma once

// KitCore
#include "KitCore/GameFlow.h"
#include "KitCore/IScene.h"
#include "KitCore/SceneDesc.h"
#include "KitCore/KitStateMachine.h"

// KitSignal
#include "KitSignal/Signal.h"
#include "KitSignal/Events.h"

// KitPrefab
#include "KitPrefab/Prefab.h"
#include "KitPrefab/CharacterDesc.h"
#include "KitPrefab/Character.h"
#include "KitPrefab/ProjectileDesc.h"
#include "KitPrefab/Projectile.h"
#include "KitPrefab/StaticObjectDesc.h"
#include "KitPrefab/StaticObject.h"
#include "KitPrefab/StaticObjectPlacement.h"

// KitObject: Studio の配置物とシーン所有のエフェクト
#include "KitObject/ObjectData.h"
#include "KitObject/ObjectPlacement.h"
#include "KitObject/EffectActor.h"

// KitBehavior: 任意の振る舞いを差し込む仕組み
#include "KitBehavior/IBehavior.h"
#include "KitBehavior/CompositeBehavior.h"
#include "KitBehavior/TargetSelector.h"
#include "KitBehavior/Actions/ChaseAction.h"
#include "KitBehavior/Actions/FleeAction.h"
#include "KitBehavior/Actions/IdleAction.h"
#include "KitBehavior/Actions/ObserveAction.h"
#include "KitBehavior/Actions/ReturnAction.h"
#include "KitBehavior/Actions/StrafeAction.h"
#include "KitBehavior/Actions/WanderAction.h"
#include "KitBehavior/Agent.h"
#include "KitBehavior/SpawnGroup.h"
#include "KitBehavior/Spawner.h"
#include "KitBehavior/MakeAgent.h"
#include "KitBehavior/MovementUtil.h"
#include "KitBehavior/ChaseBehaviorDesc.h"
#include "KitBehavior/ChaseBehavior.h"
#include "KitBehavior/FleeBehaviorDesc.h"
#include "KitBehavior/FleeBehavior.h"

// KitCharacter: プロジェクトの定義から敵と非戦闘NPCを生成する
#include "KitCharacter/CharacterCatalog.h"
#include "KitCharacter/CharacterFactory.h"
#include "KitCharacter/CombatBehavior.h"
