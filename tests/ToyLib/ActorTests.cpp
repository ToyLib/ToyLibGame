#include "TestSupport.h"
#include "ToyLib.h"
#include <string>

namespace tests {
namespace {

struct Recorder : toy::Component
{
    Recorder(toy::Actor* owner, int order, std::string& log, char id)
        : Component(owner, order), log(log), id(id) {}
    std::string& log;
    char id;
    void ProcessInput(const toy::InputState&) override { log += id; }
    void Update(float) override { log += id; }
    void OnUpdateWorldTransform() override { log += 't'; }
};

struct Probe : toy::Actor
{
    using Actor::Actor;
    std::string log;
    bool destroy = false;
    void ActorInput(const toy::InputState&) override { log += 'i'; }
    void UpdateActor(float) override
    {
        log += 'u';
        if (destroy) DestroyActor();
    }
};

void OrderAndLifetime()
{
    toy::Application app;
    auto* actors = app.GetActorManager();
    auto* a = actors->Create<Probe>();
    a->CreateComponent<Recorder>(20, a->log, 'c');
    a->CreateComponent<Recorder>(10, a->log, 'a');
    a->CreateComponent<Recorder>(10, a->log, 'b');
    actors->ProcessInput({}, false);
    actors->Update(0, false);
    CHECK(a->log == "abciuabcttt");
    a->log.clear();
    const auto handle = a->GetHandle();
    a->destroy = true;
    actors->Update(0, false);
    CHECK(!handle.Resolve());
    CHECK(a->log == "uabc");
    actors->Finalize();
    CHECK(actors->GetCount() == 0);
}

void PoseOnly()
{
    toy::Application app;
    toy::Actor actor(&app);
    const auto before = actor.GetRenderWorldTransform().GetXAxis();
    actor.SetPoseRotation(Quaternion::FromEulerDegrees(Vector3(0, 90, 0)));
    CHECK(actor.GetWorldTransform().GetXAxis() == before);
    CHECK(actor.GetRenderWorldTransform().GetXAxis() == before);
}

} // namespace

void RunActorTests()
{
    OrderAndLifetime();
    PoseOnly();
}
} // namespace tests
