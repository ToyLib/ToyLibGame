#include "Utils/Log.h"
#include "Asset/Font/TextFont.h"

namespace toy {

TextFont::TextFont()
{
}

TextFont::~TextFont()
{
    Unload();
}

bool TextFont::Load(const std::string& filePath, int pointSize)
{
    // 読み込み前に現在のフォントを閉じる。再読み込みに失敗した場合も以前のフォントは残らない。
    Unload();

    // SDL_ttf（SDL3_ttf）ではサイズが float のためキャスト
    mFont = TTF_OpenFont(filePath.c_str(), static_cast<float>(pointSize));
    if (!mFont)
    {
        toy::LogError("TTF_OpenFont failed: %s (file: %s, size: %d)", SDL_GetError(), filePath.c_str(), pointSize);
        return false;
    }

    mFilePath  = filePath;
    mPointSize = pointSize;
    return true;
}

void TextFont::Unload()
{
    if (mFont)
    {
        TTF_CloseFont(mFont);
        mFont = nullptr;
    }
}

} // namespace toy
