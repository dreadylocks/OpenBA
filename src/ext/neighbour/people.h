#pragma once
// ============================================================================
// src/ext/neighbour/people.h -- NOT RETAIL. ext.neighbour: who may move to the neighbour, and how
// ============================================================================
// The Neighbour window's People tab (neighbour_panel.cpp) lists the town's citizens; the player
// picks one or more and sends them. These are the rules that keep a move safe and the grouping
// that carries the families over intact. Standard C++ with no game types: town.cpp fills the
// list from the citizens, tests/unit/ext_neighbour_people_test.cpp links this file alone.
//
// WHY THE RULES (CitizenComponent::OnRemove, citizen_onremove.cpp, is what a departure runs):
//   - a child is linked to ONE parent (`_parent`); when that parent leaves and has a spouse, the
//     children are re-homed onto the spouse, and when it leaves with no spouse every child still
//     under age DIES (HandleLifeEvent 4). So a child whose parents all go must go too, and a child
//     goes only with one of its parents (it needs someone to arrive with);
//   - a spouse who stays is left single (OnRemove clears both spouse links): said, not refused;
//   - the town keeps at least one adult.
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Neighbour {
namespace People {

// One townsperson as the rules see them. `spouse` and `parent` are indices into the same list.
struct Person {
    std::string name;
    float       age = 0.0f;      // the game's unit (CitizenComponent +0x3C; adult at 2.0 on the stock data)
    int32_t     gender = 0;      // 0 female, 1 male (CitizenComponent +0x38)
    bool        child = false;   // under the adult age (town.cpp IsChild)
    int         spouse = -1;     // their husband or wife, -1 for none
    int         parent = -1;     // a child's linked parent (CitizenComponent::_parent), -1 for none
};

// A child's parents in town: its linked parent and that parent's spouse. Empty for an adult and
// for a child with no parent in the list.
std::vector<int> ParentsOf(const std::vector<Person>& town, int index);

// The player clicked person `index`. `selected` holds one flag per person and is changed only when
// the click is allowed (true returned); otherwise `why` (when given) says why not.
//   - picking an adult also picks each child whose parents would then all be going;
//   - un-picking an adult also un-picks each child left with no parent going;
//   - a child is picked only while one of its parents is, and un-picked only while one of its
//     parents stays;
//   - the town's last adult is never picked.
bool Toggle(const std::vector<Person>& town, std::vector<bool>& selected, int index, std::string* why);

// One household as it travels: its adults first (one, or a married couple), then the children who
// go with them. The wire's family parcel (protocol.h EncodeMembers) means exactly this, so every
// receiver, an older build too, marries the two adults and gives each child a parent.
struct Group {
    std::vector<int> members;
};

// What a move of `selected` would do.
struct Plan {
    std::vector<Group>       groups;     // one parcel each
    std::vector<std::string> notes;      // what happens to the families, one sentence each
    std::string              problem;    // empty: the move may go ahead
    int                      adults = 0;
    int                      children = 0;
};
Plan MakePlan(const std::vector<Person>& town, const std::vector<bool>& selected);

// Names as a sentence lists them: "Anna", "Anna and Tom", "Anna, Tom and Mia"; past `max` names,
// "Anna, Tom and 3 others".
std::string NameList(const std::vector<std::string>& names, size_t max);

}  // namespace People
}  // namespace Neighbour
