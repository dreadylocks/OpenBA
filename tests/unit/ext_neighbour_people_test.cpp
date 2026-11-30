// ============================================================================
// tests/unit/ext_neighbour_people_test.cpp -- who may move to the neighbour (NOT RETAIL)
// ============================================================================
// src/ext/neighbour/people.cpp (the People tab's rules and how a move is grouped into parcels) and
// the family parcel's names field (protocol.cpp EncodeNames / DecodeNames). docs/fork/NEIGHBOUR_TOWNS.md
// section 16.
// ============================================================================
#include "unit.h"

#include "ext/neighbour/people.h"
#include "ext/neighbour/protocol.h"

#include <string>
#include <vector>

using Neighbour::People::Person;
using Neighbour::People::Plan;

namespace {

Person Adult(const char* name, int gender, int spouse = -1) {
    Person p;
    p.name = name;
    p.age = 6.0f;
    p.gender = gender;
    p.spouse = spouse;
    return p;
}

Person Child(const char* name, int gender, int parent) {
    Person p;
    p.name = name;
    p.age = 1.0f;
    p.gender = gender;
    p.child = true;
    p.parent = parent;
    return p;
}

// 0 Anna + 1 Tom (married), their children 2 Mia and 3 Leo (linked to Anna, as a birth links them);
// 4 Ida, a widow, and her son 5 Ben; 6 Sam, single.
std::vector<Person> Town() {
    return {
        Adult("Anna", 0, 1), Adult("Tom", 1, 0), Child("Mia", 0, 0), Child("Leo", 1, 0),
        Adult("Ida", 0), Child("Ben", 1, 4), Adult("Sam", 1),
    };
}

bool Has(const std::vector<std::string>& notes, const std::string& text) {
    for (const std::string& n : notes) {
        if (n == text) return true;
    }
    for (const std::string& n : notes) std::printf("  note: %s\n", n.c_str());
    return false;
}

}  // namespace

UNIT_TEST(ext_neighbour_people_parents) {
    const std::vector<Person> town = Town();
    const std::vector<int> mia = Neighbour::People::ParentsOf(town, 2);
    CHECK_EQ(static_cast<int>(mia.size()), 2);   // the linked parent and her husband
    if (mia.size() == 2) {
        CHECK_EQ(mia[0], 0);
        CHECK_EQ(mia[1], 1);
    }
    CHECK_EQ(static_cast<int>(Neighbour::People::ParentsOf(town, 5).size()), 1);   // the widow's son
    CHECK(Neighbour::People::ParentsOf(town, 0).empty());                          // an adult
    CHECK(Neighbour::People::ParentsOf(town, 99).empty());
}

UNIT_TEST(ext_neighbour_people_toggle_children_follow) {
    const std::vector<Person> town = Town();
    std::vector<bool> sel;
    std::string why;

    // A child alone: refused, naming the parents to pick.
    CHECK(!Neighbour::People::Toggle(town, sel, 2, &why));
    CHECK_STREQ(why.c_str(), "Mia goes only with a parent: pick Anna or Tom first.");
    CHECK(!sel[2]);

    // One parent: the children stay with the other one.
    CHECK(Neighbour::People::Toggle(town, sel, 0, &why));
    CHECK(sel[0] && !sel[2] && !sel[3]);
    // ... and may now go with her.
    CHECK(Neighbour::People::Toggle(town, sel, 2, &why));
    CHECK(sel[2]);

    // The second parent: every child still at home goes too (left alone they would die).
    CHECK(Neighbour::People::Toggle(town, sel, 1, &why));
    CHECK(sel[0] && sel[1] && sel[2] && sel[3]);
    // ... and cannot be left behind.
    CHECK(!Neighbour::People::Toggle(town, sel, 3, &why));
    CHECK_STREQ(why.c_str(), "Leo can't stay behind without his parents.");
    CHECK(sel[3]);

    // Un-picking one parent keeps the children going with the other.
    CHECK(Neighbour::People::Toggle(town, sel, 1, &why));
    CHECK(sel[0] && !sel[1] && sel[2] && sel[3]);
    // A child may now stay (Tom stays with it).
    CHECK(Neighbour::People::Toggle(town, sel, 3, &why));
    CHECK(!sel[3]);
    // Un-picking the last parent going takes the children off the list.
    CHECK(Neighbour::People::Toggle(town, sel, 0, &why));
    CHECK(!sel[0] && !sel[2] && !sel[3]);

    // The widow's son: picking her picks him; he cannot stay without her.
    CHECK(Neighbour::People::Toggle(town, sel, 4, &why));
    CHECK(sel[4] && sel[5]);
    CHECK(!Neighbour::People::Toggle(town, sel, 5, &why));
    CHECK_STREQ(why.c_str(), "Ben can't stay behind without his mother Ida.");

    // A child with no parent in the list cannot go at all.
    std::vector<Person> orphan = {Adult("Sam", 1), Adult("Eve", 0), Child("Kit", 0, -1)};
    std::vector<bool> none;
    CHECK(!Neighbour::People::Toggle(orphan, none, 2, &why));
    CHECK_STREQ(why.c_str(), "Kit has no parent in town to go with.");
    CHECK(!Neighbour::People::Toggle(orphan, none, 99, &why));
}

UNIT_TEST(ext_neighbour_people_keeps_an_adult) {
    const std::vector<Person> town = {Adult("Sam", 1), Adult("Eve", 0)};
    std::vector<bool> sel;
    std::string why;
    CHECK(Neighbour::People::Toggle(town, sel, 0, &why));
    CHECK(!Neighbour::People::Toggle(town, sel, 1, &why));
    CHECK_STREQ(why.c_str(), "Someone has to stay: Eve is the town's last adult.");
    CHECK(!sel[1]);
    // A list made stale (or handed in whole) is refused by the plan as well.
    const Plan all = Neighbour::People::MakePlan(town, {true, true});
    CHECK_STREQ(all.problem.c_str(), "Someone has to stay: keep at least one adult in town.");
}

UNIT_TEST(ext_neighbour_people_plan_groups) {
    const std::vector<Person> town = Town();

    // Nobody: a hint, nothing to send.
    const Plan empty = Neighbour::People::MakePlan(town, {});
    CHECK(!empty.problem.empty() && empty.groups.empty());

    // The couple and both children: one household, the two adults first.
    Plan p = Neighbour::People::MakePlan(town, {true, true, true, true, false, false, false});
    CHECK(p.problem.empty());
    CHECK_EQ(p.adults, 2);
    CHECK_EQ(p.children, 2);
    CHECK_EQ(static_cast<int>(p.groups.size()), 1);
    if (p.groups.size() == 1) {
        const std::vector<int> want = {0, 1, 2, 3};
        CHECK(p.groups[0].members == want);
    }
    CHECK(p.notes.empty());

    // Tom alone with Leo, and Sam: two households (two parcels), so nobody arrives married to the
    // wrong person; the split couple and the children are explained.
    p = Neighbour::People::MakePlan(town, {false, true, false, true, false, false, true});
    CHECK(p.problem.empty());
    CHECK_EQ(static_cast<int>(p.groups.size()), 2);
    if (p.groups.size() == 2) {
        const std::vector<int> tom = {1, 3};
        const std::vector<int> sam = {6};
        CHECK(p.groups[0].members == tom);
        CHECK(p.groups[1].members == sam);
    }
    CHECK(Has(p.notes, "Tom's wife Anna stays: they part."));
    CHECK(Has(p.notes, "Leo goes with Tom; Anna stays."));
    CHECK(Has(p.notes, "Mia stays with Anna."));

    // A selection the toggle would never make is still refused: a child alone, a child left alone.
    p = Neighbour::People::MakePlan(town, {false, false, true, false, false, false, false});
    CHECK_STREQ(p.problem.c_str(), "Mia goes only with a parent.");
    p = Neighbour::People::MakePlan(town, {false, false, false, false, true, false, false});
    CHECK_STREQ(p.problem.c_str(), "Ben can't stay behind without his mother Ida.");
}

UNIT_TEST(ext_neighbour_people_name_list) {
    using Neighbour::People::NameList;
    CHECK_STREQ(NameList({}, 3).c_str(), "");
    CHECK_STREQ(NameList({"Anna"}, 3).c_str(), "Anna");
    CHECK_STREQ(NameList({"Anna", "Tom"}, 3).c_str(), "Anna and Tom");
    CHECK_STREQ(NameList({"Anna", "Tom", "Mia"}, 3).c_str(), "Anna, Tom and Mia");
    CHECK_STREQ(NameList({"Anna", "Tom", "Mia", "Leo"}, 2).c_str(), "Anna, Tom and 2 others");
    CHECK_STREQ(NameList({"Anna", "Tom", "Mia"}, 2).c_str(), "Anna, Tom and 1 other");
}

UNIT_TEST(ext_neighbour_family_names) {
    // One name per member, ';' between them; a ';' or a control character inside a name cannot split it.
    const std::string wire = Neighbour::EncodeNames({"Anna", "To;m", " Mia\n", ""});
    CHECK_STREQ(wire.c_str(), "Anna;Tom;Mia;");
    std::vector<std::string> names;
    CHECK(Neighbour::DecodeNames(wire, 4, names));
    CHECK_EQ(static_cast<int>(names.size()), 4);
    if (names.size() == 4) {
        CHECK_STREQ(names[1].c_str(), "Tom");
        CHECK_STREQ(names[3].c_str(), "");   // that one is named by the receiving game
    }
    // Not one per member: ignored, the family still arrives.
    CHECK(!Neighbour::DecodeNames(wire, 3, names));
    CHECK(!Neighbour::DecodeNames("", 1, names));
    CHECK(!Neighbour::DecodeNames("Anna", 0, names));
    // Long names are cut; UTF-8 becomes '?', as every name the game shows.
    CHECK(Neighbour::DecodeNames(std::string(40, 'x') + ";\xc3\xa9va", 2, names));
    if (names.size() == 2) {
        CHECK_EQ(names[0].size(), Neighbour::kMaxCitizenNameChars);
        CHECK_STREQ(names[1].c_str(), "?va");
    }
    CHECK(!Neighbour::DecodeNames(std::string(400, 'x'), 1, names));   // longer than any family's
}
