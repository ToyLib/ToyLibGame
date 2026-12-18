#include "TestSupport.h"
#include "../../ToyKit/src/KitLauncher/ActiveGames.h"
#include <SDL3/SDL_timer.h>

namespace tests {
void RunActiveGamesTests()
{
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / ("ActiveGames_" + std::to_string(SDL_GetTicksNS()));
    CHECK(fs::create_directory(root));
    const auto addGame = [&](const char* id) {
        fs::create_directory(root / id);
        std::ofstream(root / id / "Entry.h").put('\n');
    };
    toy::launcher::ActiveGames selection;
    CHECK(!selection.HasSource(root / "Missing"));
    fs::create_directories(root / "First" / "Assets");
    CHECK(!selection.HasSource(root));
    CHECK(!selection.Load(root));
    std::ofstream(root / "RegisterGame.cpp").put('\n');
    CHECK(!selection.HasSource(root));
    fs::remove(root / "RegisterGame.cpp");
    fs::create_directory(root / "Settings");
    addGame("First");
    CHECK(selection.HasSource(root));
    addGame("Second");
    CHECK(selection.Load(root));
    CHECK(selection.games.size() == 2);
    CHECK(!selection.games.at("First") && !selection.games.at("Second"));
    CHECK(!fs::exists(selection.file));

    selection.games.at("Second") = true;
    CHECK(selection.Save());
    addGame("Third");
    CHECK(selection.Load(root));
    CHECK(!selection.games.at("First") && selection.games.at("Second"));
    CHECK(!selection.games.at("Third"));

    const toy::launcher::LaunchRow current[] = {{"First", "First Game"}};
    CHECK(selection.Pending({}) == std::vector<std::string>{"Second"});
    CHECK(selection.Pending(current) == std::vector<std::string>{"Second"});
    selection.games.at("First") = true;
    CHECK(selection.Pending(current) == std::vector<std::string>{"Second"});
    selection.games.at("First") = false;
    selection.games.at("Second") = false;
    CHECK(selection.Pending(current).empty());
    CHECK(selection.Save());
    CHECK(fs::file_size(selection.file) == 0);
    CHECK(selection.Load(root));
    for (const auto& game : selection.games) CHECK(!game.second);

    fs::remove(selection.file);
    CHECK(selection.Load(root));
    for (const auto& game : selection.games) CHECK(!game.second);
    fs::remove_all(root);
}
} // namespace tests
