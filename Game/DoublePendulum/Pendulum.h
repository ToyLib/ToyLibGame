#pragma once

#include "Utils/MathUtil.h"

#include <cmath>

namespace doublependulum {

struct Pendulum
{
    static constexpr float UpperLength = 2.0f;
    static constexpr float LowerLength = 1.7f;
    static constexpr float Gravity = 9.81f;
    static constexpr double StepSeconds = 1.0 / 480.0;

    Vector3 upper;
    Vector3 lower;
    Vector3 upperVelocity;
    Vector3 lowerVelocity;

    void Reset(float angleOffset = 0.0f)
    {
        const float angle = 2.42f + angleOffset;
        upper = UpperLength * Vector3{std::sin(angle), -std::cos(angle), 0.0f};
        lower = upper + LowerLength * Vector3::Normalize(Vector3{-0.28f, 0.92f, 0.27f});
        upperVelocity = Vector3{0.0f, 0.0f, 0.85f};
        lowerVelocity = upperVelocity + Vector3::Cross(Vector3{0.7f, 0.0f, 0.0f}, lower - upper);
    }

    // RATTLE for two equal point masses. The constraint forces act along the
    // massless rods, and the pivot stays fixed at the origin.
    void Step()
    {
        constexpr float dt = static_cast<float>(StepSeconds);
        const Vector3 halfGravity{0.0f, -0.5f * Gravity * dt, 0.0f};
        const Vector3 oldUpperRod = upper;
        const Vector3 oldLowerRod = lower - upper;
        upperVelocity += halfGravity;
        lowerVelocity += halfGravity;
        const Vector3 predictedUpper = upper + dt * upperVelocity;
        const Vector3 predictedLower = lower + dt * lowerVelocity;
        upper = predictedUpper;
        lower = predictedLower;

        Vector3 upperCorrection;
        Vector3 lowerCorrection;
        for (int i = 0; i < 3; ++i)
        {
            const Vector3 lowerRod = lower - upper;
            const float a = Vector3::Dot(upper, oldUpperRod);
            const float b = -Vector3::Dot(upper, oldLowerRod);
            const float c = -Vector3::Dot(lowerRod, oldUpperRod);
            const float d = 2.0f * Vector3::Dot(lowerRod, oldLowerRod);
            const float firstError = 0.5f * (UpperLength * UpperLength - upper.LengthSq());
            const float secondError = 0.5f * (LowerLength * LowerLength - lowerRod.LengthSq());
            const float determinant = a * d - b * c;
            const Vector3 upperImpulse = oldUpperRod * ((d * firstError - b * secondError) / determinant);
            const Vector3 lowerImpulse = oldLowerRod * ((a * secondError - c * firstError) / determinant);
            upperCorrection += upperImpulse - lowerImpulse;
            lowerCorrection += lowerImpulse;
            upper = predictedUpper + upperCorrection;
            lower = predictedLower + lowerCorrection;
        }

        upperVelocity += (1.0f / dt) * upperCorrection + halfGravity;
        lowerVelocity += (1.0f / dt) * lowerCorrection + halfGravity;

        // Remove radial velocity at both joints using the updated rod directions.
        const Vector3 lowerRod = lower - upper;
        const float a = upper.LengthSq();
        const float b = -Vector3::Dot(upper, lowerRod);
        const float d = 2.0f * lowerRod.LengthSq();
        const float firstError = -Vector3::Dot(upper, upperVelocity);
        const float secondError = -Vector3::Dot(lowerRod, lowerVelocity - upperVelocity);
        const float determinant = a * d - b * b;
        const Vector3 upperImpulse = upper * ((d * firstError - b * secondError) / determinant);
        const Vector3 lowerImpulse = lowerRod * ((a * secondError - b * firstError) / determinant);
        upperVelocity += upperImpulse - lowerImpulse;
        lowerVelocity += lowerImpulse;
    }
};

} // namespace doublependulum
