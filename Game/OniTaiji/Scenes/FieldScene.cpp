#include "SnowScene.h"
#include "FieldScene.h"
#include "ToyLib.h"
#include "KitGameplay/MovementUtil.h"

namespace onitaiji {

void FieldScene::OnLayoutLoaded()
{
    CreatePlayAreaBoundary(Vector3(1.0f, 0.2f, 0.2f));
}

//-----------------------------------------------------------------------------
// DefineWorld — 静的オブジェクトとキャラクターの生成処理を登録する
//-----------------------------------------------------------------------------
void FieldScene::DefineWorld()
{
    RegisterStaticObject("Tree", &FieldScene::PlaceTree);
    RegisterStaticObject("Mirror", &FieldScene::PlaceMirror);
    RegisterStaticObject("Water", &FieldScene::PlaceWater);

    RegisterMaster("MasterTalk");
}

std::vector<toy::kit::PauseMenuItem> FieldScene::GetPauseMenuItems()
{
    return {toy::kit::ConfirmedPauseItem(*mConfirm, "雪原へ移動", "雪原へ移動しますか？",
        [this] { RequestChange(SnowScene::SceneID); })};
}

void FieldScene::Update(float /*deltaTime*/)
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

    // toy::DebugDraw::Box(min, max);
}

} // namespace onitaiji
