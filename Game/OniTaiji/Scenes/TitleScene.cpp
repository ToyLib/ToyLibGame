#include "TitleScene.h"
#include "ToyLib.h"

namespace onitaiji {

void TitleScene::DefineWorld()
{
    // 定点カメラ（Renderer のデフォルトビューと同じアングル）
    UseFixedCamera(Vector3(0.0f, 0.5f, -3.0f), Vector3(0.0f, 0.0f, 10.0f));

/*
    // テスト用スプライト
    auto a = CreateActor<toy::Actor>();
    auto sp = a->CreateComponent<toy::SpriteComponent>(1000);
    sp->SetTexture(GetApp()->GetAssetManager()->GetTexture(toy::Mount::Assets, "UI/target3.png"));
    a->SetPosition(Vector3(100.0f, 100.0f,0));
*/
    // 開始確認メニュー（A / Start で開く）
    auto menuDesc = toy::kit::StandardUI::Menu();
    menuDesc.layout.anchor = toy::UIAnchor::Bottom;
    menuDesc.layout.offset = Vector2(0.0f, -80.0f);
    menuDesc.layout.size   = Vector2(240.0f, 0.0f);   // 高さは項目数から自動
    mMenu = CreateActor<toy::ChoiceListActor>(menuDesc);
}

void TitleScene::ProcessInput(const toy::InputState& input)
{
    // メニュー表示中は UIStack が入力を占有するので、ここには来ない
    if (input.IsButtonPressed(toy::GameButton::A)
        || input.IsButtonPressed(toy::GameButton::Start))
    {
        mMenu->Open({ "次へ進む", "やめる" },
                    [this](int index)
                    {
                        if (index == 0)
                        {
                            // 直接シーンを指定する場合は、下の EmitSignal を次の行に置き換える。
                            // RequestChange("Field");
                            EmitSignal("Start");
                        }
                    });
    }
}

} // namespace onitaiji
