// #include "../Actors/FieldEnemies.h"
// #include "../Actors/FieldNPCs.h"
#include "FieldScene.h"
#include "SnowScene.h"
#include "ToyLib.h"
#include "KitBehavior/MovementUtil.h"

namespace onitaiji {

//-----------------------------------------------------------------------------
// DefineEnvironment — ポストエフェクト / 時間帯 / BGM
//-----------------------------------------------------------------------------
void FieldScene::DefineEnvironment()
{
    if (!LoadEnvironment("Field/Environment.json"))
    {
        GetApp()->GetTimeOfDaySystem()->SetTimeScale(6000.0f);
        GetApp()->GetTimeOfDaySystem()->SetTime(10.0f, 0.0f);
        SetSkyWeather(toy::WeatherType::CLEAR);
    }

    GetApp()->GetSoundMixer()->LoadBGM("BGM/MusMus-BGM-112.ogg");
    GetApp()->GetSoundMixer()->PlayBGM();
    GetApp()->GetSoundMixer()->SetBgmVolume(0.5f);
}

//-----------------------------------------------------------------------------
// DefineWorld — 地形と配置データを読み込み、静的オブジェクトを生成する
//-----------------------------------------------------------------------------
void FieldScene::DefineWorld()
{
    SetPlayArea(PlaceGround({.model = "Field/ground.glb"}));
    CreatePlayAreaBoundary(Vector3(1.0f, 0.2f, 0.2f));

    RegisterStaticObject("Brick", &FieldScene::PlaceBrick);
    RegisterStaticObject("Campfire", &FieldScene::PlaceCampfire);
    RegisterStaticObject("Tree", &FieldScene::PlaceTree);
    RegisterStaticObject("Mirror", &FieldScene::PlaceMirror);
    RegisterStaticObject("Water", &FieldScene::PlaceWater);
    RegisterStaticObject("WaterEffect", &FieldScene::PlaceWaterEffect);
    RegisterCharacterFile("Characters/Noriko.json");
    RegisterCharacterFile("Characters/Ninja.json");
    RegisterCharacterFile("Characters/Bunny.json");

    // 従来の C++ 生成関数を使う場合は、同じ ID の RegisterCharacterFile を外し、
    // 冒頭の対応するヘッダーと下の登録行を有効にする。
    // RegisterNPC("Noriko", MakeNoriko);
    // RegisterEnemy("Ninja", MakeNinja);
    // RegisterEnemy("Bunny", MakeBunny);

    LoadLayout<FieldScene>("Field/FieldScene.json");
}

//-----------------------------------------------------------------------------
// DefineUI — 時刻表示・移動確認ダイアログ
//-----------------------------------------------------------------------------
void FieldScene::DefineUI()
{
    auto fnt = GetApp()->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 24);
    auto uiActor = CreateActor<toy::Actor>();
    uiActor->SetPosition(Vector3(1100.0f, 10.0f, 0.0f)); // 2Dスクリーン座標として扱う

    auto text = uiActor->CreateComponent<toy::TextSpriteComponent>();
    text->SetFont(fnt);
    text->SetFormat("");
    text->SetColor(Vector3(1.0f, 1.0f, 0.0f)); // 黄
    mTextComp = text;

    // シーン移動の確認ダイアログ（ポーズメニューの「移動」から開く）
    toy::ConfirmDialogActor::Desc confirmDesc;
    confirmDesc.font = GetApp()->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 22);
    confirmDesc.pauseGame = true;   // 確認中はキャラや時間を止める
    mConfirm = CreateActor<toy::ConfirmDialogActor>(confirmDesc);
}

// ポーズメニューの「雪原へ移動」→ 確認ダイアログ（メニューの上に重ねる）
// ・「いいえ」ならポーズメニューに戻る
std::vector<toy::kit::PauseMenuItem> FieldScene::GetPauseMenuItems()
{
    toy::kit::PauseMenuItem move;
    move.label     = "雪原へ移動";
    move.closeMenu = false;   // 確認中もメニューを開いたままにする
    move.onSelect  = [this]()
    {
        mConfirm->Open("雪原へ移動しますか？",
                       [this](bool yes)
                       {
                           if (yes)
                           {
                               RequestChange(std::make_unique<SnowScene>());
                           }
                       });
    };
    return { move };
}

void FieldScene::Update(float deltaTime)
{
    UpdateCharacters(deltaTime);

    auto h = GetApp()->GetTimeOfDaySystem()->GetHour();
    auto m = GetApp()->GetTimeOfDaySystem()->GetMinute();
    (void)m;

    mTextComp->SetFormat("時刻 {:02} : {:02}  \n", h, 0);

    toy::DebugDraw::Clear();
    toy::DebugDraw::Ray(Vector3(0, 0, -100), Vector3::UnitZ, 200.0f);
    toy::DebugDraw::Ray(Vector3(0, 5, -100), Vector3::UnitZ, 200.0f);
    toy::DebugDraw::Ray(Vector3(-100, 0, 0), Vector3::UnitX, 200.0f);
    toy::DebugDraw::Ray(Vector3(-100, 5, 0), Vector3::UnitX, 200.0f);

    Vector3 pos = mPlayer->GetBody().GetPosition();
    UpdatePlayAreaBoundary(pos);
    toy::DebugDraw::Sphere(pos, 4.0f, 32);
    // toy::DebugDraw::Box(min, max);
}

} // namespace onitaiji
