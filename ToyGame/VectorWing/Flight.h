#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <random>

namespace vectorwing {

struct Point
{
    float x = 0;
    float y = 0;
    float z = 0;

    Point operator+(Point other) const { return {x + other.x, y + other.y, z + other.z}; }
    Point operator-(Point other) const { return {x - other.x, y - other.y, z - other.z}; }
    Point operator*(float amount) const { return {x * amount, y * amount, z * amount}; }
    float Dot(Point other) const { return x * other.x + y * other.y + z * other.z; }
};

inline bool SweptHit(Point aStart, Point aEnd, Point bStart, Point bEnd, float radius)
{
    const Point start = aStart - bStart;
    const Point change = (aEnd - bEnd) - start;
    const float length = change.Dot(change);
    const float time = length > 0.0f ? std::clamp(-start.Dot(change) / length, 0.0f, 1.0f) : 0.0f;
    const Point closest = start + change * time;
    return closest.Dot(closest) <= radius * radius;
}

struct Entity
{
    Point position;
    bool active = false;
};

class Flight
{
public:
    static constexpr std::size_t EnemyCount = 12;
    static constexpr std::size_t ShotCount = 24;
    static constexpr int StartingHull = 3;
    static constexpr float ScrollSpeed = 22.0f;

    explicit Flight(unsigned seed) : mRandom(seed) { Reset(); }

    void Reset()
    {
        player = {};
        enemies = {};
        shots = {};
        hull = StartingHull;
        hits = 0;
        elapsed = 0.0f;
        mSpawn = 0.15f;
        mCooldown = 0.0f;
        mInvulnerable = 0.0f;
    }

    void Step(float seconds, float horizontal, float vertical, bool fire)
    {
        if (!(seconds > 0.0f) || hull == 0)
        {
            return;
        }
        const float dt = std::min(seconds, 0.08f);
        elapsed += dt;
        const auto previousPlayer = player;
        const float length = std::max(1.0f, std::hypot(horizontal, vertical));
        player.x = std::clamp(player.x + horizontal / length * 13.0f * dt, -11.0f, 11.0f);
        player.y = std::clamp(player.y + vertical / length * 10.0f * dt, -4.5f, 6.0f);

        mCooldown = std::max(0.0f, mCooldown - dt);
        if (fire && mCooldown == 0.0f)
        {
            if (auto* shot = Available(shots))
            {
                *shot = {player + Point{0.0f, 0.0f, 1.7f}, true};
                mCooldown = 0.14f;
            }
        }

        mSpawn -= dt;
        if (mSpawn <= 0.0f)
        {
            if (auto* enemy = Available(enemies))
            {
                std::uniform_real_distribution<float> x(-10.0f, 10.0f);
                std::uniform_real_distribution<float> y(-3.8f, 5.3f);
                *enemy = {{x(mRandom), y(mRandom), 105.0f}, true};
                mSpawn += std::max(0.38f, 1.0f - 0.012f * elapsed);
            }
        }

        mInvulnerable = std::max(0.0f, mInvulnerable - dt);
        const Point enemyTravel{0.0f, 0.0f, -ScrollSpeed * dt};
        const Point shotTravel{0.0f, 0.0f, 81.0f * dt};
        for (auto& shot : shots)
        {
            if (!shot.active)
            {
                continue;
            }
            const Point next = shot.position + shotTravel;
            Entity* nearest = nullptr;
            for (auto& enemy : enemies)
            {
                if (enemy.active && (!nearest || enemy.position.z < nearest->position.z) &&
                    SweptHit(shot.position, next, enemy.position, enemy.position + enemyTravel, 1.65f))
                {
                    nearest = &enemy;
                }
            }
            if (nearest)
            {
                nearest->active = false;
                ++hits;
            }
            shot.position = next;
            shot.active = !nearest && next.z < 125.0f;
        }
        for (auto& enemy : enemies)
        {
            if (!enemy.active)
            {
                continue;
            }
            const Point next = enemy.position + enemyTravel;
            if (mInvulnerable == 0.0f && SweptHit(previousPlayer, player, enemy.position, next, 2.1f))
            {
                --hull;
                mInvulnerable = 1.0f;
                enemy.active = false;
            }
            enemy.position = next;
            enemy.active = enemy.active && next.z > -12.0f;
        }
    }

    Point player;
    std::array<Entity, EnemyCount> enemies{};
    std::array<Entity, ShotCount> shots{};
    int hull = StartingHull;
    unsigned hits = 0;
    float elapsed = 0.0f;

private:
    template<std::size_t N>
    static Entity* Available(std::array<Entity, N>& pool)
    {
        const auto slot = std::find_if(pool.begin(), pool.end(), [](const Entity& e) { return !e.active; });
        return slot == pool.end() ? nullptr : &*slot;
    }

    std::mt19937 mRandom;
    float mSpawn = 0.0f;
    float mCooldown = 0.0f;
    float mInvulnerable = 0.0f;
};

} // namespace vectorwing
