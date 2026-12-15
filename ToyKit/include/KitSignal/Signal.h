#pragma once

#include <functional>
#include <vector>

namespace toy::kit {

//=============================================================================
// Signal<TEvent>
//  Prefab が発生したイベントを通知し、ゲーム側が Connect() で処理を登録する。
//  Emit() は登録順に同期実行する。通知中は同じ Signal への追加登録や破棄を避ける。
//=============================================================================
template<typename TEvent>
class Signal
{
public:
    using Handler = std::function<void(const TEvent&)>;

    // ハンドラは Signal が保持する。参照で捕捉する変数の寿命に注意。
    void Connect(Handler handler) { mHandlers.push_back(std::move(handler)); }

    // イベントをキューに積まず、その場で全ハンドラに同じ参照を渡す。
    // 後のフレームで使う値は、ハンドラが戻る前にコピーしておく。
    void Emit(const TEvent& e) const
    {
        for (const auto& h : mHandlers)
        {
            if (h)
            {
                h(e);
            }
        }
    }

private:
    std::vector<Handler> mHandlers;
};

} // namespace toy::kit
