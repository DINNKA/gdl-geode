#pragma once
#include <asp/fs/Path.hpp>
#include <string>
#include <json/json.hpp>

using namespace nlohmann;

struct ModRM {
    uint8_t size;
    uint8_t reg;
};

namespace gdlutils {
    json loadJson(asp::fs::PathView path);
    std::string pathWithQuality(asp::fs::PathView path);
    void reloadAll();

    ModRM decodeModRM(uint8_t modrm);
}