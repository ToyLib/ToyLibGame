#include "TitleScene.h"
#include "ToyLib.h"
#include "FieldScene.h"
#include "StoryScene.h"

namespace onitaiji {

TitleScene::TitleScene()
    : toy::kit::IScene()
    , mColor(0.0f)
{
    
}

void TitleScene::DefineEnvironment()
{
    GetApp()->GetSoundMixer()->StopBGM();
    if (!LoadEnvironment("Title/Environment.json"))
    {
        GetApp()->GetTimeOfDaySystem()->SetTimeScale(0.0f);
        GetApp()->GetTimeOfDaySystem()->SetTime(14, 0);
    }
}

void TitleScene::DefineWorld()
{
    std::cout << "[TitleScene] Enter\n";
    
    
    mLogoActor = CreateActor<toy::Actor>();
    mLogoMesh = mLogoActor->CreateComponent<toy::MeshComponent>();
    mLogoMesh->SetMesh(GetApp()->GetAssetManager()->GetMesh("Logo.x"));
    mLogoMesh->SetContourFactor(1.05f);
    mLogoActor->SetScale(0.05f);

    // 定点カメラ（Renderer のデフォルトビューと同じアングル）
    auto cameraActor = CreateActor<toy::Actor>();
    auto cameraComp = cameraActor->CreateComponent<toy::FixedCameraComponent>();
    cameraComp->LookAt(Vector3(0.0f, 0.5f, -3.0f), Vector3(0.0f, 0.0f, 10.0f));
    GetApp()->GetCameraManager()->SetActiveCamera(cameraComp);

    toy::PostEffectDesc effectDesc;
    effectDesc.stage0.type = toy::PostEffectType::CRT;
    effectDesc.stage0.intensity = 1.0f;
    effectDesc.stage1.type = toy::PostEffectType::Grayscale;
    effectDesc.stage1.intensity = 1.0f;
    GetApp()->GetRenderer()->SetPostEffect(effectDesc);
/*
    // テスト用スプライト
    auto a = CreateActor<toy::Actor>();
    auto sp = a->CreateComponent<toy::SpriteComponent>(1000);
    sp->SetTexture(GetApp()->GetAssetManager()->GetTexture("UI/target3.png"));
    a->SetPosition(Vector3(100.0f, 100.0f,0));
*/
    // 開始確認メニュー（A / Start で開く）
    toy::ChoiceListActor::Desc menuDesc;
    menuDesc.font = GetApp()->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 22);
    menuDesc.layout.anchor = toy::UIAnchor::Bottom;
    menuDesc.layout.offset = Vector2(0.0f, -80.0f);
    menuDesc.layout.size   = Vector2(240.0f, 0.0f);   // 高さは項目数から自動
    mMenu = CreateActor<toy::ChoiceListActor>(menuDesc);
}

void TitleScene::UnloadScene()
{
    
}


void TitleScene::Update(float dt)
{
    mColor += dt;
    if (mColor > 1.0f)
    {
        mColor = 0.0f;
    }
    mLogoMesh->SetContourColor(Vector3(mColor, 1.0f - mColor, 0.0f));



    if (mIntensity > 0.0f)
    {
        mIntensity -= dt * 0.1f;
        if (mIntensity < 0.0f) mIntensity = 0.0f;
	}
    toy::PostEffectDesc effectDesc;
    effectDesc.stage0.type = toy::PostEffectType::CRT;
    effectDesc.stage0.intensity = 1.0f;
    effectDesc.stage1.type = toy::PostEffectType::Grayscale;
    effectDesc.stage1.intensity = mIntensity;
    GetApp()->GetRenderer()->SetPostEffect(effectDesc);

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
                            RequestChange(std::make_unique<StoryScene>());
                        }
                    });
    }
}

} // namespace onitaiji
