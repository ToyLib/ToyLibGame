#include "SnowScene.h"
#include "ToyLib.h"

namespace onitaiji {

void SnowScene::OnLayoutLoaded()
{
    CreatePlayAreaBoundary(Vector3(0.16f, 0.42f, 0.95f));
}

//-----------------------------------------------------------------------------
// DefineWorld — 配置の登録
//-----------------------------------------------------------------------------
void SnowScene::DefineWorld()
{
    RegisterMaster("SnowMasterTalk");
}

std::vector<toy::kit::PauseMenuItem> SnowScene::GetPauseMenuItems()
{
    return {toy::kit::ConfirmedPauseItem(*mConfirm, "草原へ移動", "草原へ移動しますか？",
        [this] { EmitSignal("GoField"); })};
}

void SnowScene::Update(float /*deltaTime*/)
{
    if (!mPlayer) return;
    
    auto h = GetApp()->GetTimeOfDaySystem()->GetHour();
    auto m = GetApp()->GetTimeOfDaySystem()->GetMinute();
    (void)m;
    
    mTextComp->SetFormat("時刻 {:02} : {:02}  \n", h, 0);
    toy::DebugDraw::Clear();
    toy::DebugDraw::Ray(Vector3(0, 0, -100), Vector3::UnitZ, 200.0f);
    toy::DebugDraw::Ray(Vector3(0, 5, -100), Vector3::UnitZ, 200.0f);
    toy::DebugDraw::Ray(Vector3(-100, 0, 0), Vector3::UnitX, 200.0f);
    toy::DebugDraw::Ray(Vector3(-100, 5, 0), Vector3::UnitX, 200.0f);

    if (auto* camera = CaptureActor("PlayerCamera"))
    {
        camera->SetPosition(mPlayer->GetPosition() + Vector3(0, 3, 0));
        // Fixed カメラの視線は -Z、主人公の前方は +Z。
        camera->SetRotation(Quaternion::Concatenate(
            Quaternion(Vector3::UnitY, Math::ToRadians(180.f)), mPlayer->GetRotation()));
    }
}

} // namespace onitaiji
