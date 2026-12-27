#include "../src/tiers.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
int main() {
    for (int p = 1; p <= 5000; ++p) {
        int hits = 0;
        for (auto& t : tiers::ALL) hits += p >= t.first && p <= t.last;
        assert(hits == 1);
    }
    auto name = [](int p) { return tiers::ALL[tiers::indexFor(p)].name; };
    struct { int p; char const* n; } cases[] = {{1,"Hardest"},{2,"Ultimate"},{5,"Ultimate"},{6,"Grandpa"},{10,"Grandpa"},{11,"Uncle"},{25,"Uncle"},{26,"Eternal"},{50,"Eternal"},{51,"Tsadarado"},{100,"Tsadarado"},{101,"Infernal"},{150,"Infernal"},{151,"Apocalyptic"},{250,"Apocalyptic"},{251,"Nightmare"},{500,"Nightmare"},{501,"Extreme"}};
    for (auto c : cases) assert(!std::strcmp(name(c.p), c.n));
    assert(tiers::indexFor(0) == -1);
    std::puts("tiers ok");
}
