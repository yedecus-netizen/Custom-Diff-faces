#pragma once
#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>
#include <algorithm>
#include <sstream>
#include <unordered_map>
#include <vector>

// The AREDL ranking: loaded from the last session at once, then refreshed online.
namespace aredl {
using namespace geode::prelude;

inline std::unordered_map<int, int> ranks; // GD level id -> position
inline bool fetching = false;
inline bool failed = false;
inline int revision = 0;

inline int positionOf(int levelID) {
    auto it = ranks.find(levelID);
    return it == ranks.end() ? 0 : it->second;
}

inline void loadCache() {
    std::istringstream in(Mod::get()->getSavedValue<std::string>("ranks"));
    int id, position;
    while (in >> id >> position) ranks[id] = position;
}

inline void refresh() {
    if (fetching) return;
    fetching = true;
    failed = false;
    static auto* task = new async::TaskHolder<web::WebResponse>(); // lives as long as the game
    task->spawn(
        web::WebRequest().get("https://api.aredl.net/v2/api/aredl/levels"),
        [](web::WebResponse response) {
            fetching = false;
            std::unordered_map<int, int> fresh;
            std::unordered_map<int, bool> solo;
            auto json = response.json();
            if (response.ok() && json.isOk() && json.unwrap().isArray()) {
                for (auto const& level : json.unwrap()) {
                    int const id = level["level_id"].asInt().unwrapOr(0);
                    int const position = level["position"].asInt().unwrapOr(0);
                    if (id <= 0 || position <= 0) continue;
                    if (level["status"].asString().unwrapOr("") == "Removed") continue;
                    bool const isSolo = !level["two_player"].asBool().unwrapOr(false);
                    // two player levels are listed twice; the solo placement wins
                    if (fresh.contains(id) && (solo[id] || !isSolo)) continue;
                    fresh[id] = position;
                    solo[id] = isSolo;
                }
            }
            if (fresh.empty()) {
                failed = true;
                log::warn("Could not load the AREDL (code {})", response.code());
            } else {
                ranks = std::move(fresh);
                std::string out;
                for (auto const& [id, position] : ranks) out += fmt::format("{} {}\n", id, position);
                Mod::get()->setSavedValue("ranks", out);
            }
            ++revision;
        }
    );
}

// level ids in one tier, hardest first
inline std::vector<int> levelsBetween(int first, int last) {
    std::vector<std::pair<int, int>> found;
    for (auto const& [id, position] : ranks) {
        if (position >= first && position <= last) found.push_back({position, id});
    }
    std::sort(found.begin(), found.end());
    std::vector<int> ids;
    for (auto const& entry : found) ids.push_back(entry.second);
    return ids;
}
}
