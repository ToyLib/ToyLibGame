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

// 距離が等しいときは最初に登録した対象を選ぶ。
class InteractionList
{
public:
    void Add(Prefab& target, InteractionDesc desc);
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
