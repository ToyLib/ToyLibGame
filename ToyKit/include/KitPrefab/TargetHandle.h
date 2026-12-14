#pragma once

#include <cstdint>
#include <memory>

namespace toy::kit {

class Prefab;

// 個体の寿命を延ばさずに参照する。Resolve の戻り値は呼び出し中だけ使う。
class TargetHandle
{
public:
    TargetHandle() = default;
    Prefab* Resolve() const
    {
        auto slot = mSlot.lock();
        return slot ? slot->body : nullptr;
    }

private:
    friend class Prefab;
    struct Slot { Prefab* body; uint64_t id; };
    explicit TargetHandle(const std::shared_ptr<Slot>& slot) : mSlot(slot) {}
    std::weak_ptr<Slot> mSlot;
};

} // namespace toy::kit
