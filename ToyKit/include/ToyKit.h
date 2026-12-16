#pragma once
#include "KitCore/Audio.h"

//=============================================================================
// ToyKit.h
//  ゲーム側からシーン管理、Prefab、行動、キャラクター生成をまとめて利用するためのヘッダー。
//  シーンの開始と切り替えは GameFlow、各シーンの構築手順は IScene から確認できる。
//=============================================================================

// KitCore - シーンの進行と状態管理
#include "KitStudio/StudioPaths.h"
#include "KitCore/StandardUI.h"
#include "KitParticle/ParticleDefinition.h"
#include "KitCore/GameFlow.h"
#include "KitCore/GameApplication.h"
#include "KitScene/IScene.h"
#include "KitScene/SceneDesc.h"
#include "KitScene/SceneDiagnostics.h"
#include "KitCore/KitStateMachine.h"

#include "KitHUD/HudWidgets.h"

// KitCutscene - 二人の会話演出
#include "KitCutscene/DialogueShot.h"

// KitScenario - セリフ、ナレーション、選択肢
#include "KitScenario/ScenarioPlayer.h"
#include "KitScenario/DialogueController.h"

// KitSignal - イベントの定義と通知
#include "KitSignal/Signal.h"
#include "KitSignal/Events.h"
#include "KitSignal/EventTriggerComponent.h"

// KitPrefab - 本体と生成設定
#include "KitPrefab/Prefab.h"
#include "KitPrefab/CharacterDesc.h"
#include "KitPrefab/Character.h"
#include "KitPrefab/ProjectileDesc.h"
#include "KitPrefab/Projectile.h"
#include "KitPrefab/StaticObjectDesc.h"
#include "KitPrefab/StaticObject.h"
#include "KitPrefab/StaticObjectPlacement.h"

// KitObject - Studio の配置物とシーン所有のエフェクト
#include "KitObject/ObjectData.h"
#include "KitObject/ObjectPlacement.h"
#include "KitObject/EffectActor.h"

// KitBehavior - 個体の行動、状態遷移、出現管理
#include "KitBehavior/IBehavior.h"
#include "KitBehavior/Interaction.h"
#include "KitBehavior/Cooldown.h"
#include "KitBehavior/TimedRound.h"
#include "KitBehavior/ResourcePool.h"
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
#include "KitBehavior/PatrolBehavior.h"
#include "KitBehavior/ChaseBehaviorDesc.h"
#include "KitBehavior/ChaseBehavior.h"
#include "KitBehavior/FleeBehaviorDesc.h"
#include "KitBehavior/FleeBehavior.h"

// KitCharacter - キャラクター定義の検索、生成、戦闘 AI
#include "KitCharacter/CharacterCatalog.h"
#include "KitCharacter/CharacterFactory.h"
#include "KitCharacter/PlayerControls.h"
#include "KitCharacter/StandardPlayerBehavior.h"
#include "KitCharacter/CombatBehavior.h"
