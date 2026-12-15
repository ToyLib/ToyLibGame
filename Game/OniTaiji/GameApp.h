#include "Engine/Core/Application.h"
#include "KitCore/GameFlow.h"

namespace onitaiji {

class GameApp : public toy::Application
{
public:
    GameApp();
protected:
    const char* GetGameWindowTitle() const override { return "Oni Taiji"; }
    bool UsesEnvironmentShortcut() const override { return false; }
    void InitGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float deltaTime) override;
    void ShutdownGame() override;
    
private:
    std::unique_ptr<toy::kit::GameFlow> mGameFlow;
};

} // namespace onitaiji
