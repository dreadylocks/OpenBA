#pragma once
// ============================================================================
// src/ext/neighbour/town.h -- NOT RETAIL. ext.neighbour: what a parcel does to the town
// ============================================================================
// The game-touching half of milestone M1 (docs/fork/NEIGHBOUR_TOWNS.md): goods out of and into
// the town's storage, a family out of the town, a family into it. Main thread only, during a
// game. Every function checks the world is there and returns 0 / false when it is not.
//
// GOODS are named on the wire by their resource's path (ComponentDescription::GetPath), e.g. the
// template a storage slot holds; both PCs run the same game data, so the path resolves to the
// same material on the other side. An unknown path, or one that is not a raw material, is refused.
//
// PEOPLE leave as the player picked them in the Neighbour window (people.h has the rules), removed in
// one frame, children first (CitizenComponent::OnRemove kills an under-age child whose last parent is
// gone: a tombstone and a death line, not a departure). They travel household by household, one
// family parcel each. An arriving family is new citizens made the way a birth makes one (a copy of a
// townsperson's own template, CitizenComponent::Initialize, RegisterEntity), standing where a
// townsperson stands, with the names they had when the parcel carries them; they find a house and
// work on their own, like a nomad group the player accepted.
// ============================================================================

#include <cstdint>
#include <string>
#include <vector>

#include "ext/neighbour/people.h"     // People::Person
#include "ext/neighbour/protocol.h"   // FamilyMember

class ComponentDescription;

namespace Neighbour {
namespace Town {

bool InGame();

// One raw material the town holds, summed over every storage (count minus what is reserved for
// a pickup).
struct Stock {
    ComponentDescription* resource = nullptr;
    std::string           path;        // the wire name
    int                   available = 0;
};
// Every material with available > 0, in a stable order (by path).
std::vector<Stock> ListGoods();
// The material's display name (its own string table), or the path's file name.
std::string DisplayName(const ComponentDescription* resource);

// Take up to `count` of `resource` out of the town's storage; returns what was taken.
int TakeGoods(const ComponentDescription* resource, int count);
// Put up to `count` of the material at `path` into the town's storage, round robin over every
// storage that accepts it and has room; returns what fitted (-1: the path is not a raw material).
int GiveGoods(const std::string& path, int count);

// A family as it travels (protocol.h FamilyMember: adults first, then children).
using Member = FamilyMember;

// One townsperson as the Neighbour window lists them.
struct Citizen {
    const void*    key = nullptr;   // the CitizenComponent: the row's identity from one refresh to the next
    People::Person person;          // the rules' view; spouse / parent are indices into the same list
    std::string    work;            // their job as the game's lists name it ("Laborer", "Student", "Child")
    bool           housed = false;
};
// Every citizen of the town, house by house (each household's adults first, oldest first, then its
// children), the homeless last.
std::vector<Citizen> ListPeople();

// One household on its way (one family parcel): its members and their names, in the same order.
struct Household {
    std::vector<Member>      members;
    std::vector<std::string> names;
};
// Move the citizens named by `keys` to the neighbour. The move is planned again from the town as it
// is now (People::MakePlan; someone gone since is left out); when it may go ahead, every traveller
// leaves in this frame, children first. Returns the households (empty, with `why`, when nobody left).
std::vector<Household> SendPeople(const std::vector<const void*>& keys, std::string* why);
// Make an arriving family; returns how many citizens were made (0: no townsperson to copy). `names`
// (one per member, or empty) replaces the names the game would give them; an empty name keeps it.
int ReceiveFamily(const std::vector<Member>& members, const std::vector<std::string>& names);

}  // namespace Town
}  // namespace Neighbour
