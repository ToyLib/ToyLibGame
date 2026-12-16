//======================================================================
// CameraManager
//
//  ・複数の CameraComponent を登録・管理する
//  ・登録したカメラのうち、同時に有効にできるのは 1 台まで。
//  ・カメラ切替時：
//       - 直前カメラの位置/注視点を次カメラへ渡す
//       - 必要なら OnActivated() 内でスムーズな遷移を実装可能
//
//  ※ CameraComponent 側の想定
//     - RegisterCamera() / UnregisterCamera() は
//       CameraComponent の ctor / dtor から呼ばれる想定
//======================================================================
#pragma once

#include "Camera/CameraTransition.h"
#include "Utils/Tween.h"
#include <optional>
#include <cstdint>
#include <vector>
#include <algorithm>

namespace toy {

class CameraComponent;
class IRenderer;

class CameraManager
{
public:
    CameraManager() = default;
    ~CameraManager() = default;

    //------------------------------------------------------------------
    // カメラ登録
    //  - CameraComponent のコンストラクタから呼ぶ想定
    //------------------------------------------------------------------
    void RegisterCamera(CameraComponent* cam);

    //------------------------------------------------------------------
    // カメラ登録解除
    //  - CameraComponent のデストラクタから呼ぶ想定
    //  - アクティブ中のカメラが消える場合は Active をクリア
    //------------------------------------------------------------------
    void UnregisterCamera(CameraComponent* cam);

    //------------------------------------------------------------------
    // アクティブカメラ切替
    //
    //  ・同じカメラを再指定した場合は何もしない
    //  ・前カメラの
    //        - 位置 (CameraPosition)
    //        - 注視点 (CameraTarget)
    //    を取得して、
    //        → 次カメラの OnActivated(prevPos, prevTarget)
    //    に渡す
    //
    //  ・前カメラは Disable
    //  ・新カメラは Enable
    //------------------------------------------------------------------
    void SetActiveCamera(CameraComponent* next);

    //------------------------------------------------------------------
    // 現在アクティブなカメラを取得
    //------------------------------------------------------------------
    CameraComponent* GetActiveCamera() const { return mActiveCamera; }

    //------------------------------------------------------------------
    // 登録済みカメラ一覧（デバッグ用途など）
    //------------------------------------------------------------------
    const std::vector<CameraComponent*>& GetAllCameras() const { return mCameras; }

    // 一時視点の更新は開始した側が行う。0 は開始失敗。古い ID からの操作は無視する。
    using ViewID = std::uint64_t;
    enum class ViewState { Inactive, Moving, Holding, Returning, Restored };
    [[nodiscard]] ViewID BeginTemporaryView(IRenderer& renderer, const Vector3& eye,
                                            const Vector3& target, float seconds,
                                            Ease ease = Ease::SmoothStep);
    // 復帰先を維持したまま、現在の構図から次の構図へ切り替える。
    bool RetargetTemporaryView(IRenderer& renderer, ViewID id, const Vector3& eye,
                               const Vector3& target, float seconds);
    bool HasTemporaryView() const { return mView.has_value(); }
    float TemporaryViewWeight(ViewID id) const;
    bool ReturnTemporaryView(ViewID id, float seconds);
    // 復帰したフレームだけ Restored を返す。中断では完了通知を行わない。
    ViewState UpdateTemporaryView(IRenderer& renderer, ViewID id, float dt);
    bool CancelTemporaryView(IRenderer& renderer, ViewID id);

private:
    struct TemporaryView
    {
        Matrix4 original;
        CameraTransition path;
        Tween tween;
        bool returning = false;
        bool retargeted = false;
    };
    std::optional<TemporaryView> mView;
    ViewID mViewID = 0;
    std::vector<CameraComponent*> mCameras{};
    CameraComponent* mActiveCamera { nullptr };
};

} // namespace toy
