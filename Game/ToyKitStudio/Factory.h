#pragma once

#include <string>
#include <array>

namespace studio {

struct Collider
{
    std::array<float, 3> offset = {0, 0, 0};
    std::array<float, 3> scale = {1, 1, 1};
};

struct Character
{
    std::string model;
    std::string id;
    std::string name;
    bool npc = false;
    float scale = 1;
    float yaw = 180;
    Collider body;
    Collider attack{{0, 0, 1}, {0.6f, 1, 0.6f}};
    float fov = 60;
    float sight = 15;
    int hp = 30;
    int damage = 10;
    bool retaliate = false;
    float wander = 4;
    float disengage = 37.5f;
    float speed = 4;
    int idle = 0;
    int flee = 1;
};

struct Snippets
{
    std::string header;
    std::string source;
    std::string registration;
};

bool ValidId(const std::string& id);
Snippets Generate(const Character& character);

} // namespace studio
