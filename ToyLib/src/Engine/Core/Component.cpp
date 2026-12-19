#include "Engine/Core/Component.h"
#include "Engine/Core/Actor.h"
#include <iostream>

namespace toy {

//-------------------------------------------------------------
// Component
// ・Actor に紐づく機能ブロックの基底クラス
// ・デフォルト実装では何もせず、派生クラスで用途ごとに拡張する
//-------------------------------------------------------------

// コンストラクタ
//  owner: 所有する Actor
//  order: Update の優先度（小さいほど先に Update される）
Component::Component(Actor* a, int order)
    : mOwnerActor(a)
    , mUpdateOrder(order)
{
}

// デストラクタ（基底では特別な処理なし）
Component::~Component()
{
    
}

// 毎フレーム更新（基底では何もしない）
// ・派生クラス側で必要な処理を実装する
void Component::OnUpdate(float deltaTime)
{
    (void)deltaTime;
}

// 既定では所有する Actor の位置を使う。固有のオフセットを持つ場合は派生クラスで上書きする。
Vector3 Component::GetPosition() const
{
    return mOwnerActor->GetPosition();
}

} // namespace toy
