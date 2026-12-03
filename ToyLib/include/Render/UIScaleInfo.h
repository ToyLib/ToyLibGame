#pragma once

#include "Utils/MathUtil.h"

#include <cmath>
#include <optional>

namespace toy {

// Window coordinates come from SDL. Pixel coordinates use the renderer's
// drawable size. UI coordinates use the origin and scale of SpriteComponent.
// Points outside the drawable area are converted without clipping.
struct UIScaleInfo
{
    float screenW  { 0.0f };
    float screenH  { 0.0f };

    float virtualW { 0.0f };
    float virtualH { 0.0f };

    float scaleX   { 1.0f };
    float scaleY   { 1.0f };
    float scale    { 1.0f };
    float offsetX  { 0.0f };
    float offsetY  { 0.0f };

    std::optional<Vector2> WindowToPixels(const Vector2& point, const Vector2& windowSize) const
    {
        if (!ValidDrawableSize() || !PositiveFinite(windowSize.x) || !PositiveFinite(windowSize.y))
        {
            return std::nullopt;
        }
        return FinitePoint(Vector2{point.x * (screenW / windowSize.x),
                                   point.y * (screenH / windowSize.y)});
    }

    std::optional<Vector2> PixelsToUI(const Vector2& point) const
    {
        if (!ValidDrawableSize() || !PositiveFinite(scale))
        {
            return std::nullopt;
        }
        return FinitePoint(Vector2{(point.x - offsetX) / scale, (point.y - offsetY) / scale});
    }

    std::optional<Vector2> UIToPixels(const Vector2& point) const
    {
        if (!ValidDrawableSize() || !PositiveFinite(scale))
        {
            return std::nullopt;
        }
        return FinitePoint(Vector2{offsetX + point.x * scale, offsetY + point.y * scale});
    }

private:
    static bool PositiveFinite(float value)
    {
        return value > 0.0f && std::isfinite(value);
    }

    bool ValidDrawableSize() const
    {
        return PositiveFinite(screenW) && PositiveFinite(screenH);
    }

    static std::optional<Vector2> FinitePoint(const Vector2& point)
    {
        if (!std::isfinite(point.x) || !std::isfinite(point.y))
        {
            return std::nullopt;
        }
        return point;
    }
};

} // namespace toy
