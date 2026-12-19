#pragma once

namespace toy {
class Texture;

// 画像の生成のみを担当する。共有と解放はファイル由来の画像と同じキャッシュで行う。
namespace BuiltinTextures {
bool White(Texture& texture);
bool SoftShadow(Texture& texture);
bool RoundedRect(Texture& texture, int radius, int lineWidth);
}
}
