#pragma once
// ============================================================================
// src/ext/neighbour/farm.h -- NOT RETAIL. ext.neighbour: livestock and seeds for the neighbour
// ============================================================================
// docs/fork/NEIGHBOUR_TOWNS.md §18. The pure half: which animals leave, how many a town can take in,
// which seeds the window offers. Standard C++ with no game types: town.cpp fills these from the
// town's pastures and its agriculture list, tests/unit/ext_neighbour_farm_test.cpp links this file
// alone.
//
// A KIND is a template (an animal's, a crop's or an orchard tree's), here a small index the caller
// gives each one.
// ============================================================================

#include <string>
#include <vector>

namespace Neighbour {
namespace Farm {

// A pasture (PastureComponent): the kind it keeps (-1: none chosen yet), how many it may hold
// (ComputeCapacity) and how many it holds (its animal list).
struct Pen {
    int kind = -1;
    int capacity = 0;
    int held = 0;
};

// How many animals of `kind` the town can take in now: what its pastures of that kind can still hold,
// less the animals of that kind roaming free (`roaming`), which a pasture adopts first
// (PastureComponent::AdoptWanderers). Never below 0.
int Room(const std::vector<Pen>& pens, int kind, int roaming);

// One of the town's animals: its kind and the pasture it is in (an index into the caller's pens,
// -1: roaming free). Each pasture's animals in the order of its list.
struct Animal {
    int kind = -1;
    int pen = -1;
};

// Which animals of `kind` leave when `count` go (indices into `herd`, at most `count`): those roaming
// free first, then one at a time from whichever pasture holds the most of that kind still, the newest
// in its list first. A small herd keeps its animals longest.
std::vector<int> PickAnimals(const std::vector<Animal>& herd, int kind, int count);

// The seeds the window offers: ours, in our order, without those the neighbour has when its list is
// known (`theirsKnown`); all of ours when it is not (the receiver keeps what it has already).
std::vector<std::string> SeedsToOffer(const std::vector<std::string>& ours, const std::vector<std::string>& theirs,
                                      bool theirsKnown);

}  // namespace Farm
}  // namespace Neighbour
