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

// ---- livestock and seeds (docs/fork/NEIGHBOUR_TOWNS.md §18; the pure rules are farm.h) ----------
// The town's agriculture list (CitizenBehavior +0x120) holds every crop, orchard tree and livestock
// kind the town may plant or keep: the start's, and what it bought from merchants. A kind is a
// template, named on the wire by its path as goods are.
//
// SEEDS COPY: a crop or orchard kind (a template with a NaturalResourceDescription) is given exactly
// as a merchant's seeds are, CitizenBehavior::RemoveEntity (0x140091a20, a misnomer: the
// append-if-absent into +0x120 that TradeUI::OnTradeButton calls for a bought seed). The sender keeps
// it.
//
// ANIMALS MOVE. They leave the sender's town as one that dies of old age does, EntityList::QueueDestroy
// (0x1400c49d0: AnimalComponent::Update's own death path, which yields nothing; LivestockComponent::
// OnRemove takes it off its pasture). They arrive as a merchant's do: the kind goes on the receiver's
// list (RemoveEntity, as the purchase does) and TradeComponent::SpawnPurchasedLivestock (0x14005ace0)
// puts them on a trading post's ground, where a pasture of that kind adopts them
// (PastureComponent::AdoptWanderers). A town with no finished trading post gets them in the pasture
// itself, PastureComponent::SpawnLivestock (0x140128670) with no parent: retail's fresh stocking (the
// debug menu's "fill pastures"). Either way only as many as its pastures of that kind have room for
// (farm.h Room): the rest wait.

// A kind the town has, as the Neighbour window lists it.
struct Kind {
    ComponentDescription* tmpl = nullptr;
    std::string           path;        // the wire name
    std::string           name;        // as the game names it (its SelectDescription's text)
    int                   count = 0;   // animals the town keeps (ListLivestock)
};
// The crop and orchard kinds on the town's agriculture list, in the list's order.
std::vector<Kind> ListSeeds();
// The livestock the town keeps, in its pastures and roaming free, by kind (count > 0), by name.
std::vector<Kind> ListLivestock();
// A kind's name as the game shows it (the town hall's Agriculture tab), or its path's file name.
std::string KindName(const ComponentDescription* tmpl);
// Take up to `count` animals of `tmpl` out of the town (farm.h PickAnimals); returns how many left.
int TakeLivestock(const ComponentDescription* tmpl, int count);
// Put up to `count` animals of the kind at `path` into the town; returns how many arrived (-1: the
// path is not a livestock kind in this game's data). `waitWhy` (when given) says why the rest wait.
int GiveLivestock(const std::string& path, int count, std::string* waitWhy);
// Give the town the crop or orchard kind at `path`: 1 added, 0 it had it, -1 not a seed in this game.
int GiveSeed(const std::string& path);
// The display name of the kind at `path` (the file name when this game does not know it).
std::string KindNameOf(const std::string& path);

}  // namespace Town
}  // namespace Neighbour
