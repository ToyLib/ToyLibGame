#include "TestSupport.h"
#include "ToyLib.h"
#include "Physics/SphereQueries.h"

namespace tests {
namespace {
using namespace toy;

ColliderComponent* Box(Actor& actor, uint32_t flags, float x)
{
    actor.SetPosition(Vector3(x, 0, 0));
    auto* c = actor.CreateComponent<ColliderComponent>();
    c->SetFlags(flags);
    auto* bounds = c->GetBoundingVolume();
    bounds->ComputeBoundingVolume(Vector3(-1,-1,-1), Vector3(1,1,1));
    actor.ComputeWorldTransform();
    return c;
}

void Contacts()
{
    Application app;
    auto& world = *app.GetPhysWorld();
    Actor player(&app), obstacle(&app);
    auto* body = Box(player, C_PLAYER_TEAM, 0);
    auto* wall = Box(obstacle, C_WALL, 1.5f);
    CHECK(world.GetColliderCount() == 2);
    CollisionRules custom;
    custom.Add(C_PLAYER_TEAM | C_BODY, C_WALL, Response::Overlap);
    world.SetCollisionRules(custom);
    world.Step();
    CHECK(body->Contacts().empty());
    body->AddFlag(C_BODY);
    world.Step();
    CHECK(body->Contacts().size() == 1 && player.GetPosition() == Vector3::Zero);
    world.SetCollisionRules(CollisionRules::Defaults());
    wall->SetIsTrigger(true);
    world.Step();
    CHECK(body->Contacts().size() == 1);
    CHECK(player.GetPosition() == Vector3::Zero);
    wall->SetEnabled(false);
    world.Step();
    CHECK(body->Contacts().empty());
    wall->SetEnabled(true);
    wall->SetIsTrigger(false);
    world.Step();
    CHECK(player.GetPosition().x < -0.49f);
    auto contact = body->Contacts().front();
    CHECK(contact.Resolve() == wall);
    obstacle.RemoveComponent(wall);
    CHECK(!contact.Resolve());
    auto* replacement = Box(obstacle, C_WALL, 1);
    auto handle = replacement->GetHandle();
    CHECK(!contact.Resolve() && handle.Resolve() == replacement);
    obstacle.DestroyActor();
    CHECK(!handle.Resolve());
    obstacle.RemoveComponent(replacement);
    CHECK(world.GetColliderCount() == 1);
}

void Queries()
{
    Application app;
    auto& world = *app.GetPhysWorld();
    Actor obstacle(&app);
    Box(obstacle, C_WALL, 4);
    RaycastHit hit;
    CHECK(world.Raycast(Vector3::Zero, Vector3::UnitX, 10, C_WALL, hit));
    CHECK(hit.actor == &obstacle);
    CHECK(!world.Raycast(Vector3::Zero, Vector3::UnitX, 1, C_WALL, hit));
    CHECK(physics::SpheresOverlap(Vector3::Zero, 1, Vector3::UnitX, 1));
    CHECK(!physics::SpheresOverlap(Vector3::Zero, 1, Vector3(3,0,0), 1));

    Polygon floor;
    floor.offsetA = Vector3(-4,0,-4);
    floor.offsetB = Vector3(0,0,4);
    floor.offsetC = Vector3(4,0,-4);
    world.SetGroundPolygons({floor});
    GroundHit ground;
    CHECK(world.GetGroundHitAt(Vector3(0,2,0), ground));
    CHECK(ground.source == GroundSource::Terrain && ground.y == 0);
    CHECK(!world.GetGroundHitAt(Vector3(9,2,9), ground));
}
} // namespace

void RunPhysicsTests()
{
    Contacts();
    Queries();
}
} // namespace tests
