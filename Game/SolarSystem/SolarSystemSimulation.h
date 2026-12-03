#pragma once

#include <array>
#include <cmath>
#include <numbers>

namespace solarsystem {

struct Planet
{
    const char* name;
    double orbitAU;
    double yearDays;
    double rotationDays;
    double radiusKm;
    double tiltDegrees;
    double initialPhase;
    std::array<float, 3> color;
};

inline constexpr std::array Planets{
    Planet{"Mercury", 0.387, 87.97, 58.646, 2439.7, 0.03, 0.1, {0.62f, 0.52f, 0.43f}},
    Planet{"Venus", 0.723, 224.70, -243.025, 6051.8, 2.64, 1.4, {0.93f, 0.69f, 0.40f}},
    Planet{"Earth", 1.0, 365.26, 0.99727, 6371.0, 23.44, 2.6, {0.22f, 0.52f, 0.96f}},
    Planet{"Mars", 1.524, 686.98, 1.02596, 3389.5, 25.19, 3.5, {0.91f, 0.35f, 0.20f}},
    Planet{"Jupiter", 5.203, 4332.59, 0.41354, 69911.0, 3.13, 4.4, {0.86f, 0.66f, 0.49f}},
    Planet{"Saturn", 9.537, 10759.22, 0.444, 58232.0, 26.73, 5.5, {0.95f, 0.80f, 0.54f}},
    Planet{"Uranus", 19.191, 30688.5, -0.71833, 25362.0, 82.23, 0.9, {0.48f, 0.88f, 0.87f}},
    Planet{"Neptune", 30.069, 60182.0, 0.67125, 24622.0, 28.32, 2.2, {0.27f, 0.47f, 0.92f}},
};

inline constexpr double Tau = 2.0 * std::numbers::pi;
inline constexpr double DaysPerSecond = 24.0;
inline constexpr std::size_t SaturnIndex = 5;

inline double Phase(double days, double period)
{
    return Tau * std::remainder(days, std::abs(period)) / period;
}

inline double OrbitAngle(const Planet& planet, double days)
{
    return planet.initialPhase + Phase(days, planet.yearDays);
}

} // namespace solarsystem
