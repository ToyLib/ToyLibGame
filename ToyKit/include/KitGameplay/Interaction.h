#pragma once

#include "KitPrefab/TargetHandle.h"
#include <functional>
#include <string>
#include <vector>

namespace toy::kit {

struct InteractionDesc
{
    float radius = 2.f;
    std::string prompt;
    // ヒント表示と入力時に評価する。登録内容やゲームの状態は変更しない。
    std::function<bool()> available;
    std::function<void()> onInteract;
};

// 各対象の radius 内で操作可能な相手のうち、高さを含む距離が最も近い相手を選ぶ。
// 同距離なら先に登録した相手を優先する。
class InteractionList
{
public:
    void Add(Prefab& target, InteractionDesc desc);
    // 候補がなければ nullptr。戻り値は次の Add や Clear をまたいで保持しない。
    const InteractionDesc* Find(const Prefab* player) const;
    bool TryInteract(const Prefab* player) const;
    void Clear() { mEntries.clear(); }

private:
    struct Entry
    {
        TargetHandle target;
        InteractionDesc desc;
    };
    std::vector<Entry> mEntries;
};

} // namespace toy::kit
