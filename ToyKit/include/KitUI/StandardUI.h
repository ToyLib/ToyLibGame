#pragma once

#include "UI/ChoiceListActor.h"

namespace toy::kit {

// 標準アセットを使うメニュー。返された設定はシーンごとに上書きできる。
struct StandardUI
{
    static constexpr auto FontPath = "ToyKit/Font/rounded-mplus-1c-bold.ttf";
    static constexpr int MenuFontSize = 22;
    static constexpr auto DecideSound = "ToyKit/SE/MenuDecide.wav";
    static constexpr auto CancelSound = "ToyKit/SE/MenuCancel.wav";

    static ChoiceListActor::Desc Menu()
    {
        ChoiceListActor::Desc list;
        list.defaultFontPath = FontPath;
        list.defaultFontSize = MenuFontSize;
        list.layout.size = Vector2(300, 0);
        list.frame.bgColor = Vector3(.045f, .075f, .14f);
        list.frame.bgAlpha = .92f;
        list.frame.lineColor = Vector3(.45f, .74f, .92f);
        list.cursorColor = Vector3(.12f, .45f, .76f);
        list.cursorAlpha = .8f;
        list.textColor = Vector3(.76f, .83f, .92f);
        list.decideSound = DecideSound;
        list.cancelSound = CancelSound;
        return list;
    }
};

struct ResultDesc
{
    std::string title;
    bool retry = true;
    std::string titleScene;
    std::string retryText = "再挑戦";
    std::string titleText = "タイトルへ";
    ChoiceListActor::Desc list = StandardUI::Menu();
};

} // namespace toy::kit
