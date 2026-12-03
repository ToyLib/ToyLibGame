#include "Physics/SphereQueries.h"

#include <cmath>

namespace toy::physics {
namespace {

bool ValidRadius(float radius)
{
    return std::isfinite(radius) && radius >= 0;
}

} // namespace

bool SpheresOverlap(const Vector3& a, float radiusA, const Vector3& b, float radiusB)
{
    if (!ValidRadius(radiusA) || !ValidRadius(radiusB))
    {
        return false;
    }

    const double dx = static_cast<double>(a.x) - b.x;
    const double dy = static_cast<double>(a.y) - b.y;
    const double dz = static_cast<double>(a.z) - b.z;
    const double reach = static_cast<double>(radiusA) + radiusB;
    return dx * dx + dy * dy + dz * dz <= reach * reach;
}

std::optional<double> SweepSpheres(const Vector3& aStart, const Vector3& aEnd, float radiusA,
                                   const Vector3& bStart, const Vector3& bEnd, float radiusB)
{
    if (!ValidRadius(radiusA) || !ValidRadius(radiusB))
    {
        return std::nullopt;
    }

    const double x = static_cast<double>(aStart.x) - bStart.x;
    const double y = static_cast<double>(aStart.y) - bStart.y;
    const double z = static_cast<double>(aStart.z) - bStart.z;
    const double dx = (static_cast<double>(aEnd.x) - bEnd.x) - x;
    const double dy = (static_cast<double>(aEnd.y) - bEnd.y) - y;
    const double dz = (static_cast<double>(aEnd.z) - bEnd.z) - z;
    const double reach = static_cast<double>(radiusA) + radiusB;
    const double speedSq = dx * dx + dy * dy + dz * dz;
    const double distanceSq = x * x + y * y + z * z;
    if (!std::isfinite(distanceSq) || !std::isfinite(speedSq))
    {
        return std::nullopt;
    }
    if (distanceSq <= reach * reach)
    {
        return 0.0;
    }

    const double toward = -(x * dx + y * dy + z * dz);
    if (toward <= 0.0)
    {
        return std::nullopt;
    }

    // The cross product avoids subtracting two large along-path distances.
    const double crossX = y * dz - z * dy;
    const double crossY = z * dx - x * dz;
    const double crossZ = x * dy - y * dx;
    const double discriminant = speedSq * (reach * reach) -
        (crossX * crossX + crossY * crossY + crossZ * crossZ);
    if (discriminant < 0.0)
    {
        return std::nullopt;
    }

    const double contact = (distanceSq - reach * reach) / (toward + std::sqrt(discriminant));
    return contact <= 1.0 ? std::optional{contact} : std::nullopt;
}

} // namespace toy::physics
