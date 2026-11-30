// ============================================================================
// tests/unit/ext_neighbour_farm_test.cpp -- livestock and seeds for the neighbour (NOT RETAIL)
// ============================================================================
// src/ext/neighbour/farm.cpp (which animals leave, how many a town takes in, which seeds the window
// offers) and the wire pieces of the livestock and seeds parcels (protocol.cpp EncodeKinds /
// DecodeKinds, ValidParcelKind, ReturnedParcelId, the save payload with the new kinds).
// docs/fork/NEIGHBOUR_TOWNS.md section 18.
// ============================================================================
#include "unit.h"

#include "ext/neighbour/farm.h"
#include "ext/neighbour/protocol.h"

#include <string>
#include <vector>

using Neighbour::Farm::Animal;
using Neighbour::Farm::Pen;

namespace {

Pen MakePen(int kind, int capacity, int held) {
    Pen p;
    p.kind = kind;
    p.capacity = capacity;
    p.held = held;
    return p;
}

Animal MakeAnimal(int kind, int pen) {
    Animal a;
    a.kind = kind;
    a.pen = pen;
    return a;
}

}  // namespace

// Room: the free places of every pasture of the kind, less the animals of the kind roaming free (a
// pasture adopts those first); a pasture of another kind, or of none yet, gives no room.
UNIT_TEST(ext_neighbour_farm_room) {
    const std::vector<Pen> pens = {MakePen(0, 10, 4), MakePen(1, 8, 0), MakePen(0, 6, 6), MakePen(-1, 0, 0),
                                   MakePen(0, 3, 5)};   // the last is over capacity (births): no room, not less
    CHECK(Neighbour::Farm::Room(pens, 0, 0) == 6);
    CHECK(Neighbour::Farm::Room(pens, 0, 2) == 4);
    CHECK(Neighbour::Farm::Room(pens, 0, 9) == 0);
    CHECK(Neighbour::Farm::Room(pens, 1, 0) == 8);
    CHECK(Neighbour::Farm::Room(pens, 2, 0) == 0);    // no pasture keeps it
    CHECK(Neighbour::Farm::Room(pens, -1, 0) == 0);
    CHECK(Neighbour::Farm::Room({}, 0, 0) == 0);
}

// PickAnimals: roaming free first, then one at a time from the pasture holding the most of the kind
// still, the newest of each pasture first; never another kind, never more than asked or held.
UNIT_TEST(ext_neighbour_farm_pick_animals) {
    // 0 roaming sheep, pasture 0: 3 sheep (1, 2, 3), pasture 1: 1 sheep (4) and a cow (5), 6 a roaming cow.
    const std::vector<Animal> herd = {MakeAnimal(0, -1), MakeAnimal(0, 0), MakeAnimal(0, 0), MakeAnimal(0, 0),
                                      MakeAnimal(0, 1),  MakeAnimal(1, 1), MakeAnimal(1, -1)};
    const std::vector<int> one = Neighbour::Farm::PickAnimals(herd, 0, 1);
    CHECK(one.size() == 1 && one[0] == 0);
    const std::vector<int> three = Neighbour::Farm::PickAnimals(herd, 0, 3);
    // the roaming one, then pasture 0's newest twice (it holds 3, then 2, against pasture 1's 1)
    CHECK(three.size() == 3 && three[0] == 0 && three[1] == 3 && three[2] == 2);
    const std::vector<int> four = Neighbour::Farm::PickAnimals(herd, 0, 4);
    // pasture 0 is down to 1, as pasture 1: the lower index goes first on a tie
    CHECK(four.size() == 4 && four[3] == 1);
    const std::vector<int> all = Neighbour::Farm::PickAnimals(herd, 0, 50);
    CHECK(all.size() == 5);
    bool sheepOnly = true;
    for (int i : all) sheepOnly = sheepOnly && herd[static_cast<size_t>(i)].kind == 0;
    CHECK(sheepOnly);
    const std::vector<int> cows = Neighbour::Farm::PickAnimals(herd, 1, 2);
    CHECK(cows.size() == 2 && cows[0] == 6 && cows[1] == 5);
    CHECK(Neighbour::Farm::PickAnimals(herd, 0, 0).empty());
    CHECK(Neighbour::Farm::PickAnimals(herd, 2, 3).empty());
}

// SeedsToOffer: ours without the neighbour's when its list is known, all of ours when it is not.
UNIT_TEST(ext_neighbour_farm_seeds_to_offer) {
    const std::vector<std::string> ours = {"Template/Wheat.rsc", "Template/Apple.rsc", "Template/Corn.rsc",
                                           "Template/Wheat.rsc"};
    const std::vector<std::string> theirs = {"Template/Corn.rsc", "Template/Pear.rsc"};
    const std::vector<std::string> known = Neighbour::Farm::SeedsToOffer(ours, theirs, true);
    CHECK(known.size() == 2 && known[0] == "Template/Wheat.rsc" && known[1] == "Template/Apple.rsc");
    const std::vector<std::string> unknown = Neighbour::Farm::SeedsToOffer(ours, theirs, false);
    CHECK(unknown.size() == 3 && unknown[2] == "Template/Corn.rsc");
    CHECK(Neighbour::Farm::SeedsToOffer(ours, ours, true).empty());
    CHECK(Neighbour::Farm::SeedsToOffer({}, theirs, true).empty());
}

// A seeds parcel's body and the agri message's list: paths, ',' between them.
UNIT_TEST(ext_neighbour_farm_kinds_on_the_wire) {
    const std::vector<std::string> kinds = {"Template\\Crops\\Wheat.rsc", "Template/Apple Tree.rsc"};
    const std::string text = Neighbour::EncodeKinds(kinds);
    CHECK(text == "Template\\Crops\\Wheat.rsc,Template/Apple Tree.rsc");
    std::vector<std::string> back;
    CHECK(Neighbour::DecodeKinds(text, back) && back == kinds);
    CHECK(Neighbour::DecodeKinds("A.rsc,A.rsc,B.rsc", back) && back.size() == 2);   // a repeat is one kind
    std::string many;
    for (int i = 0; i <= Neighbour::kMaxKinds; ++i) many += (i > 0 ? "," : "") + std::string("K") + std::to_string(i);
    const char* bad[] = {"", ",", "A.rsc,", ",A.rsc", "A\x01.rsc", "A\x7f"};
    for (const char* b : bad) CHECK(!Neighbour::DecodeKinds(b, back));
    CHECK(!Neighbour::DecodeKinds(many, back));                              // more than kMaxKinds
    CHECK(!Neighbour::DecodeKinds(std::string(256, 'x'), back));            // a path too long
    CHECK(Neighbour::DecodeKinds(std::string(255, 'x'), back) && back.size() == 1);
    CHECK(Neighbour::EncodeKinds({}).empty());
}

// The parcel kinds, and a return's id.
UNIT_TEST(ext_neighbour_farm_parcel_kinds) {
    for (const char* k : {"goods", "family", "livestock", "seeds"}) CHECK(Neighbour::ValidParcelKind(k));
    for (const char* k : {"", "Goods", "animals", "seed"}) CHECK(!Neighbour::ValidParcelKind(k));
    const std::string id = "lx2abcd3k-4";
    const std::string back = Neighbour::ReturnedParcelId(id);
    CHECK(back == "r_lx2abcd3k-4" && Neighbour::ValidParcelId(back));
    CHECK(Neighbour::IsReturnedParcel(back) && !Neighbour::IsReturnedParcel(id));
    CHECK(!Neighbour::IsReturnedParcel("r") && !Neighbour::IsReturnedParcel("r_") && !Neighbour::IsReturnedParcel("rx_1"));
    const std::string longId(40, 'a');
    const std::string longBack = Neighbour::ReturnedParcelId(longId);
    CHECK(longBack.size() == Neighbour::kMaxParcelIdChars && Neighbour::ValidParcelId(longBack) &&
          Neighbour::IsReturnedParcel(longBack));
    // A livestock body is the goods form.
    std::vector<std::pair<std::string, int>> animals;
    CHECK(Neighbour::DecodeGoods("Template/Sheep.rsc:6,Template/Cow.rsc:2", animals) && animals.size() == 2 &&
          animals[0].second == 6);
}

// The save payload keeps livestock and seeds parcels as it keeps the others, with no new format
// (still v5), in the outbox and the waiting list.
UNIT_TEST(ext_neighbour_farm_parcels_in_the_save) {
    Neighbour::SavedState s;
    s.room = "river";
    Neighbour::Parcel sheep;
    sheep.id = "a1-1";
    sheep.kind = Neighbour::kKindLivestock;
    sheep.body = "Template/Sheep.rsc:6";
    Neighbour::Parcel seeds;
    seeds.id = "a1-2";
    seeds.kind = Neighbour::kKindSeeds;
    seeds.body = "Template/Wheat.rsc,Template/Apple.rsc";
    s.outbox = {sheep, seeds};
    Neighbour::Parcel waiting = sheep;
    waiting.id = "r_b7-3";
    waiting.from = "Brookvale";
    s.waiting = {waiting};
    CHECK(Neighbour::kPayloadFormat == 5);
    const std::vector<uint8_t> bytes = Neighbour::EncodeState(s);
    Neighbour::SavedState back;
    CHECK(Neighbour::DecodeState(Neighbour::kPayloadFormat, bytes, back));
    CHECK(back.outbox.size() == 2 && back.outbox[0].kind == "livestock" && back.outbox[0].body == sheep.body &&
          back.outbox[1].kind == "seeds" && back.outbox[1].body == seeds.body);
    CHECK(back.waiting.size() == 1 && back.waiting[0].id == "r_b7-3" && back.waiting[0].from == "Brookvale" &&
          back.waiting[0].kind == "livestock");
    // A kind no build knows still makes the payload unreadable (a damaged save, not a guess).
    s.outbox[0].kind = "dragons";
    CHECK(!Neighbour::DecodeState(Neighbour::kPayloadFormat, Neighbour::EncodeState(s), back));
}
