#include "TestSupport.h"
#include "../../Game/StarRelayRaw/Round.h"

namespace tests {
void RunStarRelayRawTests()
{
    using game_entry::StarRelayRaw::Round;
    Round r;
    r.Tick(30);
    CHECK(r.Remaining() == 25 && !r.Hit());
    CHECK(r.Activate() && !r.Hit());
    r.Tick(1.5f);
    CHECK(r.Hit() && !r.Hit());
    CHECK(r.Score() == 4.5 && r.elapsed == 1.5);
    r.Tick(1.3f);
    CHECK(r.Hit() && !r.Activate());
    r.Tick(2.2f);
    CHECK(r.Activate());
    r.Tick(12);
    CHECK(!r.Finished() && r.Hit());
    CHECK(r.state == Round::State::Timeout && !r.Activate());

    r = {};
    r.Start();
    CHECK(!r.CanDeliver(true));
    r.collected = Round::StarCount;
    CHECK(!r.CanDeliver(false) && r.CanDeliver(true));
    r.Tick(25);
    CHECK(!r.CanDeliver(true));
    CHECK(r.state == Round::State::Timeout && r.Remaining() == 0);
}
}
