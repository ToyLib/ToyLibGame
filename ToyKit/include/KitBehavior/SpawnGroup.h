#pragma once

#include "KitPrefab/Prefab.h"
#include <algorithm>
#include <memory>
#include <vector>

namespace toy::kit {

// Scene が所有する Agent の集合。演出の時計は Prefab の Actor 更新で進む。
// Signal 内での自己破棄を避けるため、回収は Scene 更新の先頭に限定する。
template<class TAgent>
class SpawnGroup
{
public:
    explicit SpawnGroup(LifecycleDesc desc = {}) : mDesc(desc) {}

    TAgent& Spawn(std::unique_ptr<TAgent> agent)
    {
        auto& result = *agent;
        mAgents.push_back(std::move(agent));
        result.GetBody().Spawn(mDesc);
        return result;
    }

    template<class CanUpdate>
    void Update(float deltaTime, CanUpdate canUpdate)
    {
        std::erase_if(mAgents, [](const auto& a) { return a->GetBody().CanCollect(); });

        // 行動中に追加された Agent は次の更新から参加する。
        const auto count = mAgents.size();
        for (size_t i = 0; i < count; ++i)
        {
            auto& agent = *mAgents[i];
            const auto& body = agent.GetBody();
            if (body.IsActive() && canUpdate(body)) agent.Update(deltaTime);
        }
    }

    void Update(float deltaTime)
    {
        Update(deltaTime, [](const auto&) { return true; });
    }

private:
    LifecycleDesc mDesc;
    std::vector<std::unique_ptr<TAgent>> mAgents;
};

} // namespace toy::kit
