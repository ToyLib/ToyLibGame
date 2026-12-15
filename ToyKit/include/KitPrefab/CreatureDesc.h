#pragma once

#include "Utils/MathUtil.h"
#include "Physics/ColliderFlags.h"

#include <cstdint>
#include <string>

namespace toy::kit {

//=============================================================================
// CreatureDesc
//  Creature Prefab の構築情報（設計方針 5/16）。
//  JSON へシリアライズできる範囲（プリミティブ/配列/入れ子構造体）に収め、
//  実行時オブジェクトへの参照やランタイム状態は持たない。
//=============================================================================
struct CreatureDesc
{
    // メッシュ
    std::string model;
    std::string footstepSound;
    float footstepVolume = 1.0f;
    float       scale         = 1.0f;
    float       yawOffsetDeg  = 0.0f;
    bool        toonRender    = false;
    float       contourFactor = 1.0f;

    // ルートモーションを打ち消したいボーン名（空なら何もしない）
    std::string cancelRootTranslationBone;

    // コライダー
    // Offset は元モデルの単位（scale が掛かる）。Collider の Scale は掛からない。
    Vector3  colliderOffset = Vector3::Zero;
    Vector3  colliderScale  = Vector3::One;
    uint32_t colliderFlags  = 0;

    // 重力
    bool useGravity       = true;
    bool enableGroundPose = true;

    // 名前ビルボード（空文字なら非表示。fontPath はゲーム側アセットなので必ず指定する）
    std::string displayName;
    std::string fontPath    = "";
    int         fontSize    = 40;
    float       nameYOffset = 4.0f;
    bool useSceneNameBoard = true;
    float nameMaxDistance = 0.0f; // 0: 常時表示
    float nameFadeDistance = 0.0f; // 最大距離の手前でフェードする幅
    Vector3     nameColor   = Vector3(1.0f, 0.0f, 0.0f);

    // ターゲット表示スプライト（空文字なら非表示）
    std::string candidateTexture;
    std::string lockedTexture;

    // Prefab の視界センサー。Humanoid はロックオン時もこの設定を使う。
    bool     enableVision     = false;
    float    visionFovDeg     = 90.0f;
    float    visionMaxDist    = 15.0f;
    float    visionNearDist   = 4.0f;
    toy::ViewFilter visionFilter {};
    bool     visionRequireLOS = false;
};

} // namespace toy::kit
