// ============================================================================
// src/ext/neighbour/farm.cpp -- NOT RETAIL. ext.neighbour: livestock and seeds (farm.h)
// ============================================================================

#include "ext/neighbour/farm.h"

#include <algorithm>
#include <map>

namespace Neighbour {
namespace Farm {

int Room(const std::vector<Pen>& pens, int kind, int roaming) {
    if (kind < 0) return 0;
    int room = 0;
    for (const Pen& p : pens) {
        if (p.kind != kind) continue;
        if (p.capacity > p.held) room += p.capacity - p.held;
    }
    room -= roaming > 0 ? roaming : 0;
    return room > 0 ? room : 0;
}

std::vector<int> PickAnimals(const std::vector<Animal>& herd, int kind, int count) {
    std::vector<int> out;
    if (count <= 0 || kind < 0) return out;
    // Roaming free first, in the town's order.
    for (size_t i = 0; i < herd.size() && static_cast<int>(out.size()) < count; ++i) {
        if (herd[i].kind == kind && herd[i].pen < 0) out.push_back(static_cast<int>(i));
    }
    // Then each pasture's animals of the kind, the newest (the back of its list) first.
    std::map<int, std::vector<int>> byPen;
    for (size_t i = 0; i < herd.size(); ++i) {
        if (herd[i].kind == kind && herd[i].pen >= 0) byPen[herd[i].pen].push_back(static_cast<int>(i));
    }
    while (static_cast<int>(out.size()) < count) {
        // The pasture holding the most still (the lowest index on a tie).
        std::vector<int>* fullest = nullptr;
        for (auto& kv : byPen) {
            if (!kv.second.empty() && (fullest == nullptr || kv.second.size() > fullest->size())) fullest = &kv.second;
        }
        if (fullest == nullptr) break;
        out.push_back(fullest->back());
        fullest->pop_back();
    }
    return out;
}

std::vector<std::string> SeedsToOffer(const std::vector<std::string>& ours, const std::vector<std::string>& theirs,
                                      bool theirsKnown) {
    std::vector<std::string> out;
    for (const std::string& s : ours) {
        if (std::find(out.begin(), out.end(), s) != out.end()) continue;
        if (theirsKnown && std::find(theirs.begin(), theirs.end(), s) != theirs.end()) continue;
        out.push_back(s);
    }
    return out;
}

}  // namespace Farm
}  // namespace Neighbour
