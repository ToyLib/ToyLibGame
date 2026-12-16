#pragma once

namespace toy {

// メイン画面のフェード後、Present 前に同期して呼ぶ。Renderer は参照を保持しない。
class IRenderOverlay
{
public:
    virtual ~IRenderOverlay() = default;
    virtual void Submit() = 0;
};

} // namespace toy
