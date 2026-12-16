#include <iostream>
#include <exception>
#include <string_view>

namespace tests {
void RunRuntimeTests();
void RunRenderTests();
void RunSceneTests();
void RunCharacterTests();
void RunBehaviorTests();
void RunSensorTests();
void RunLockOnTests();
void RunLayoutTests();
void RunHudTests();
void RunStudioConfigTests();
void RunCharacterDesignerTests();
void RunScenarioTests();
void RunEnvironmentTests();
void RunOniTaijiTests();
void RunStarRelayTests();
}

int main(int argc, char** argv)
{
    const std::string_view suite = argc > 1 ? argv[1] : "";
    bool matched = false;
    auto run = [&](std::string_view name, void (*test)()) {
        if (argc == 1 || suite == name)
        {
            matched = true;
            test();
        }
    };
    try
    {
        run("Runtime", tests::RunRuntimeTests);
        run("Render", tests::RunRenderTests);
        run("Scene", tests::RunSceneTests);
        run("Character", tests::RunCharacterTests);
        run("Behavior", tests::RunBehaviorTests);
        run("Sensor", tests::RunSensorTests);
        run("LockOn", tests::RunLockOnTests);
        run("Layout", tests::RunLayoutTests);
        run("Hud", tests::RunHudTests);
        run("StudioConfig", tests::RunStudioConfigTests);
        run("CharacterDesigner", tests::RunCharacterDesignerTests);
        run("Scenario", tests::RunScenarioTests);
        run("Environment", tests::RunEnvironmentTests);
        run("OniTaiji", tests::RunOniTaijiTests);
        run("StarRelay", tests::RunStarRelayTests);
    }
    catch (const std::exception& error)
    {
        std::cerr << suite << " tests failed: " << error.what() << '\n';
        return 1;
    }
    return matched ? 0 : 1;
}
