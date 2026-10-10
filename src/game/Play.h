#pragma once
#include <cstdint>
#include <string>

namespace firstdawn {
struct PlayOptions {
    std::string base, resources, saveDirectory, script, capture, language, civilization;
    uint32_t seed = 1;
    bool smoke = false, diagnostic = false, reveal = false, simulate = false, catalog = false;
};
int play(const PlayOptions& options);
}
