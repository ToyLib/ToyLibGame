#include "KitCore/StudioPaths.h"
#include "StoryScene.h"

namespace onitaiji {

void StoryScene::DefineWorld()
{
    auto a = CreateActor<toy::Actor>();
    auto mesh = a->CreateComponent<toy::SkeletalMeshComponent>();
    mesh->SetMesh(GetApp()->GetAssetManager()->GetMesh(toy::kit::StudioPaths::Model("Hero/hero_m.fbx")));
    a->SetScale(0.001f);
    a->SetPosition(Vector3(0.0f, 0.0f, 0.0f));
    Quaternion q = Quaternion::Identity;
    a->SetRotation(q);
    mesh->GetAnimPlayer()->Play(17);

    auto font = GetApp()->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 20);
    // メッセージボックス生成
    toy::MessageBoxActor::Desc d;
    d.layout.anchor = toy::UIAnchor::Bottom;
    d.layout.offset = Vector2(0, -20);
    d.layout.size   = Vector2(680, 180);
    d.padding = Vector2(18, 14);
    d.frame.bgAlpha = 0.6f;
    d.lineGapPx = 3;
    d.font = font;
    d.textColor = Vector3(0.8, 0.8, 0.8);

    mMsgActor = CreateActor<toy::MessageBoxActor>(d);

    // メッセージに添える選択肢（位置はメッセージボックスが右上に合わせる）
    toy::ChoiceListActor::Desc choiceDesc;
    choiceDesc.font = font;
    choiceDesc.layout.size = Vector2(220.0f, 0.0f);   // 高さは項目数から自動
    choiceDesc.allowCancel = false;                   // どちらかを必ず選ばせる
    mMsgActor->AttachChoiceList(CreateActor<toy::ChoiceListActor>(choiceDesc));

    try
    {
        toy::kit::ScenarioCatalog scenarios;
        scenarios.Load(toy::kit::StudioPaths::Base(*GetApp()->GetAssetManager()));
        mScenario.Play(*mMsgActor, scenarios.Get("Story"), [this](const std::string& signal)
        {
            if (signal == "GoField") RequestChange("Field");
            else RequestChange("Title");
        }, {}, EnvironmentHandler());
    }
    catch (const std::exception& error)
    {
        SDL_Log("Story: %s", error.what());
        RequestChange("Title");
    }

    // 定点カメラ
    auto cameraActor = CreateActor<toy::Actor>();
    auto cameraComp = cameraActor->CreateComponent<toy::FixedCameraComponent>();
    cameraComp->LookAt(Vector3(0.0f, 1.5f, -3.0f), Vector3(0.0f, 1.5f, 0.0f));
    GetApp()->GetCameraManager()->SetActiveCamera(cameraComp);
}

} // namespace onitaiji
