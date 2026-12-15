#pragma once

#include <cstdint>
#include <memory>

namespace toy::kit {

class Prefab;

//=============================================================================
// TargetHandle
//  対象の寿命を延ばさずに、フレームをまたいで同じ個体を参照する。
//  使用時に Resolve() で本体を取得する。参照が失効すると nullptr を返す。
//=============================================================================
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
