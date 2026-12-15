#include <iostream>
#include <exception>
#include <string_view>

namespace tests {
void RunRuntimeTests();
void RunRenderTests();
void RunStudioTests();
void RunCharacterTests();
void RunBehaviorTests();
void RunSensorTests();
void RunLockOnTests();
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
        run("Studio", tests::RunStudioTests);
        run("Character", tests::RunCharacterTests);
        run("Behavior", tests::RunBehaviorTests);
        run("Sensor", tests::RunSensorTests);
        run("LockOn", tests::RunLockOnTests);
    }
    catch (const std::exception& error)
    {
        std::cerr << suite << " tests failed: " << error.what() << '\n';
        return 1;
    }
    return matched ? 0 : 1;
}
