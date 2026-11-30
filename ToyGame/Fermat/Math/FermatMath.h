#pragma once

#include <cstdint>
#include <optional>

namespace fermat {

enum class ResidualSign
{
    Negative = -1,
    Zero = 0,
    Positive = 1
};

struct FermatPoint
{
    std::uint64_t a;
    std::uint64_t b;
    std::uint64_t c;
    double distance;
    ResidualSign sign;
    bool exact;
};

namespace math {

constexpr unsigned MinExponent = 2;
constexpr unsigned MaxExponent = 8;
constexpr double DefaultFalloff = 12.0;

// An empty result indicates overflow.
std::optional<std::uint64_t> IntPow(std::uint64_t base, unsigned exponent);
std::optional<std::uint64_t> SumOfPowers(std::uint64_t a, std::uint64_t b, unsigned exponent);

// Returns the greatest integer whose power is at most value. A zero exponent is invalid.
std::optional<std::uint64_t> IntegerNthRoot(std::uint64_t value, unsigned exponent);

// An empty result indicates an invalid coordinate, unsupported exponent, or overflow.
std::optional<FermatPoint> Evaluate(std::uint64_t a, std::uint64_t b, std::uint64_t c,
                                    unsigned exponent);

// Display functions use positive coordinates and exponents in [MinExponent, MaxExponent].
double CalculateIdealC(double a, double b, unsigned exponent);
double CalculateDistance(double c, double idealC);
double CalculateIntensity(double distance, double falloff = DefaultFalloff);

} // namespace math
} // namespace fermat
