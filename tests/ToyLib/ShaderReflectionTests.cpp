#include "ShaderReflection.h"
#include "TestSupport.h"
#include <algorithm>
#include <fstream>
#include <iostream>

using namespace toy::reflection;
static std::vector<uint8_t> Read(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error(path);
    return {std::istreambuf_iterator<char>(file), {}};
}

int main(int argc, char** argv)
{
    CHECK(argc == 3);
    Module m;
    std::string error;
    auto bytes = Read("Stripped.spv");
    CHECK(Parse(bytes, m, error));
    CHECK(m.stage == VK_SHADER_STAGE_COMPUTE_BIT && m.local[0] == 64);
    CHECK(m.bindings.size() == 2 && m.bindings[0].block.children.at(0).stride == 32);
    CHECK(m.pushes.at(0).children.at(1).offset == 4 && m.pushes[0].children[1].name.empty());
    CHECK(Dump(m).find("binding=1") != std::string::npos);
    CHECK(!Parse({}, m, error) && !error.empty());
    CHECK(!Parse(std::span(bytes).first(bytes.size()-1), m, error));
    const std::string entry = "main";
    auto it = std::search(bytes.begin(), bytes.end(), entry.begin(), entry.end());
    CHECK(it != bytes.end());
    *it = 'x';
    CHECK(!Parse(bytes, m, error) && error.find("main") != std::string::npos);
    bytes[0] = 0;
    CHECK(!Parse(bytes, m, error));
}
