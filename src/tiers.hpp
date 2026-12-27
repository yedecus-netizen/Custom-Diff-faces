#pragma once
#include <array>

namespace tiers {
struct Tier {
    int first, last;      // AREDL positions, inclusive
    char const* name;     // first line of the label (second line is "Demon")
    char const* sprite;   // nullptr = the game's own extreme demon face
};

inline constexpr std::array<Tier, 10> ALL {{
    {501, 1000000, "Extreme", nullptr},
    {251, 500, "Nightmare", "nightmare.png"},
    {151, 250, "Apocalyptic", "apocalyptic.png"},
    {101, 150, "Infernal", "infernal.png"},
    {51, 100, "Tsadarado", "tsadarado.png"},
    {26, 50, "Eternal", "eternal.png"},
    {11, 25, "Uncle", "uncle.png"},
    {6, 10, "Grandpa", "grandpa.png"},
    {2, 5, "Ultimate", "ultimate.png"},
    {1, 1, "Hardest", "hardest.png"},
}};

inline int indexFor(int position) {
    for (int i = 0; i < static_cast<int>(ALL.size()); ++i) {
        if (position >= ALL[i].first && position <= ALL[i].last) return i;
    }
    return -1;
}
}
