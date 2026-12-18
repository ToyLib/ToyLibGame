#include "TestSupport.h"
#include "ToyLib.h"
#include "Asset/Material/Texture.h"
#include "Render/RenderBackendState.h"
#include <array>
#include <chrono>
#include <cstdio>

namespace
{
struct UploadSmoke final : toy::Application
{
    static constexpr int Counts[] = {0, 1, 10, 100};
    static constexpr int Frames = 30;
    std::shared_ptr<toy::TextFont> font;
    std::array<std::shared_ptr<toy::Texture>, 100> textures;
    int frame{};

    void InitGame() override
    {
        font = GetAssetManager()->GetFont(toy::Mount::ToyKit, "Font/rounded-mplus-1c-bold.ttf", 22);
        CHECK(font);
        GetRenderer()->SetVSync(true);
    }

    void UpdateGame(float) override
    {
        using Clock = std::chrono::steady_clock;
        if (frame >= 4 * Frames)
        {
            SDL_Event quit{};
            quit.type = SDL_EVENT_QUIT;
            CHECK(SDL_PushEvent(&quit));
            return;
        }
        const int count = Counts[frame / Frames];
        const auto start = Clock::now();
        size_t bytes = 0;
        for (int i = 0; i < count; ++i)
        {
            char text[32];
            std::snprintf(text, sizeof(text), "FPS %03d %02d", frame, i);
            auto& texture = textures[i];
            texture = GetRenderer()->CreateTextTexture(text, Vector3(1,1,1), font);
            CHECK(texture);
            bytes += size_t(texture->GetWidth()) * texture->GetHeight() * 4;
        }
        const auto ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        std::fprintf(stderr, "upload %d %d %zu %.6f\n", frame++, count, bytes, ms);
    }

    void ShutdownGame() override
    {
        textures = {};
        font.reset();
    }
};
}

int main()
{
    toy::RenderBackendState::Get().Set(toy::ParseRenderBackend("VK"));
    UploadSmoke app;
    CHECK(app.Initialize());
    app.RunLoop();
    app.Shutdown();
    CHECK(app.frame == 120);
}
