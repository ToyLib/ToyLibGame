// c++ -std=c++20 -I ToyLib/include tests/Render/UIScaleInfoTests.cpp -o /tmp/ui-scale-tests
#include "Render/UIScaleInfo.h"

#include <cassert>
#include <limits>

namespace {

void Expect(const std::optional<Vector2>& point, float x, float y)
{
    assert(point);
    assert(std::abs(point->x - x) < 0.001f);
    assert(std::abs(point->y - y) < 0.001f);
}

} // namespace

int main()
{
    toy::UIScaleInfo ui{.screenW = 1280.0f, .screenH = 720.0f};
    Expect(ui.WindowToPixels(Vector2{100.0f, 75.0f}, Vector2{1280.0f, 720.0f}), 100.0f, 75.0f);
    Expect(ui.PixelsToUI(Vector2{100.0f, 75.0f}), 100.0f, 75.0f);

    ui.screenW = 2800.0f;
    ui.screenH = 1600.0f;
    ui.scale = 2.0f;
    ui.offsetX = 120.0f;
    ui.offsetY = 80.0f;
    const auto physical = ui.WindowToPixels(Vector2{110.0f, 70.0f}, Vector2{1400.0f, 800.0f});
    Expect(physical, 220.0f, 140.0f);
    Expect(ui.PixelsToUI(*physical), 50.0f, 30.0f);
    Expect(ui.UIToPixels(Vector2{50.0f, 30.0f}), physical->x, physical->y);
    Expect(ui.PixelsToUI(Vector2{0.0f, 0.0f}), -60.0f, -40.0f);

    ui.offsetX = 0.0f;
    ui.offsetY = 0.0f;
    ui.scale = 1.25f;
    // Legacy projection and mouse conversion agree at non-native aspect ratios.
    const auto mouse = ui.WindowToPixels(Vector2{334.0f, 210.0f}, Vector2{1400.0f, 800.0f});
    Expect(mouse, 668.0f, 420.0f);
    Expect(ui.PixelsToUI(*mouse), 668.0f / ui.scale, 420.0f / ui.scale);

    assert(!ui.WindowToPixels(Vector2{0.0f, 0.0f}, Vector2{0.0f, 800.0f}));
    assert(!ui.PixelsToUI(Vector2{std::numeric_limits<float>::infinity(), 0.0f}));
    ui.scale = 0.0f;
    assert(!ui.PixelsToUI(Vector2{0.0f, 0.0f}));
    assert(!ui.UIToPixels(Vector2{0.0f, 0.0f}));
    ui.scale = 1.0f;
    ui.screenH = 0.0f;
    assert(!ui.WindowToPixels(Vector2{0.0f, 0.0f}, Vector2{1400.0f, 800.0f}));
    assert(!ui.PixelsToUI(Vector2{0.0f, 0.0f}));
}
