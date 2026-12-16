#include "Camera/CameraManager.h"
#include "Camera/CameraComponent.h"
#include "Render/IRenderer.h"

namespace toy {

void CameraManager::RegisterCamera(CameraComponent *cam)
{
    if (!cam)
    {
        return;
    }
    mCameras.push_back(cam);
}

void CameraManager::UnregisterCamera(CameraComponent* cam)
{
    if (!cam)
    {
        return;
    }
    
    auto it = std::find(mCameras.begin(), mCameras.end(), cam);
    if (it != mCameras.end())
    {
        // アクティブカメラが消える場合は無効化
        if (mActiveCamera == cam)
        {
            mActiveCamera = nullptr;
        }

        mCameras.erase(it);
    }
}

//------------------------------------------------------------------
// SetActiveCamera
//
//  ・アクティブカメラを切替える
//  ・前カメラ → 次カメラへ
//      「最後に描画していた位置/注視点」を引き継ぐため
//      prevPos / prevTarget を渡す
//------------------------------------------------------------------
void CameraManager::SetActiveCamera(CameraComponent *next)
{
    // 既にアクティブなら何もしない
    if (mActiveCamera == next)
    {
        return;
    }

    Vector3 prevPos    = Vector3::Zero;
    Vector3 prevTarget = Vector3::Zero;

    // 旧カメラの情報を取得
    if (mActiveCamera)
    {
        prevPos    = mActiveCamera->GetCameraPosition();
        prevTarget = mActiveCamera->GetCameraTarget();

        // 旧カメラは無効化
        mActiveCamera->SetIsEnabled(false);
    }

    // 切替
    mActiveCamera = next;

    if (mActiveCamera)
    {
        // 切り替え先の OnActivated() で視点を補間できるよう、直前のカメラ位置と注視点を渡す。
        mActiveCamera->OnActivated(prevPos, prevTarget);

        // 新カメラは有効化
        mActiveCamera->SetIsEnabled(true);
    }
}

CameraManager::ViewID CameraManager::BeginTemporaryView(IRenderer& renderer, const Vector3& eye,
                                                        const Vector3& target, float seconds, Ease ease)
{
    if (mView) return 0;
    if (++mViewID == 0) ++mViewID;
    // 復帰用にカメラのポインタを保持せず、開始時のビューを軌道に保存する。
    const auto original = renderer.GetViewMatrix();
    mView.emplace(TemporaryView{original, CameraTransition(original, eye, target), Tween(seconds, ease)});
    if (mView->tween.IsFinished()) renderer.SetViewMatrix(mView->path.ViewAt(1.f));
    return mViewID;
}

bool CameraManager::RetargetTemporaryView(IRenderer& renderer, ViewID id, const Vector3& eye,
                                          const Vector3& target, float seconds)
{
    if (!mView || id != mViewID || mView->returning || !std::isfinite(seconds) ||
        seconds < 0.f || (eye - target).IsZero()) return false;
    mView->retargeted = true;
    mView->path = CameraTransition(renderer.GetViewMatrix(), eye, target);
    mView->tween = Tween(seconds, Ease::SmoothStep);
    if (seconds == 0.f) renderer.SetViewMatrix(mView->path.ViewAt(1.f));
    return true;
}

float CameraManager::TemporaryViewWeight(ViewID id) const
{
    return mView && id == mViewID ? mView->tween.GetValue() : 0.f;
}

bool CameraManager::ReturnTemporaryView(ViewID id, float seconds)
{
    if (!mView || id != mViewID || mView->returning) return false;
    if (mView->retargeted)
    {
        // 早送りで補間中に終了した場合も、最後に表示した構図から開始時のビューへ戻す。
        auto world = mView->path.ViewAt(mView->tween.GetValue());
        world.Invert();
        const auto eye = world.GetTranslation();
        mView->path = CameraTransition(mView->original, eye, eye + world.GetZAxis());
        mView->tween = Tween(0.f, Ease::SmoothStep);
    }
    mView->returning = true;
    mView->tween.Retarget(0.f, seconds);
    return true;
}

CameraManager::ViewState CameraManager::UpdateTemporaryView(IRenderer& renderer, ViewID id, float dt)
{
    if (!mView || id != mViewID) return ViewState::Inactive;
    auto& tween = mView->tween;
    if (!mView->returning && tween.IsFinished()) return ViewState::Holding;
    tween.Update(dt);
    if (mView->returning && tween.IsFinished())
    {
        CancelTemporaryView(renderer, id);
        return ViewState::Restored;
    }
    renderer.SetViewMatrix(mView->path.ViewAt(tween.GetValue()));
    if (mView->returning) return ViewState::Returning;
    return tween.IsFinished() ? ViewState::Holding : ViewState::Moving;
}

bool CameraManager::CancelTemporaryView(IRenderer& renderer, ViewID id)
{
    if (!mView || id != mViewID) return false;
    renderer.SetViewMatrix(mView->original);
    mView.reset();
    return true;
}

} // namespace toy
