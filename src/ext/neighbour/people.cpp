// ============================================================================
// src/ext/neighbour/people.cpp -- NOT RETAIL. ext.neighbour: the rules of a move (people.h)
// ============================================================================

#include "ext/neighbour/people.h"

#include "ext/neighbour/protocol.h"   // kMaxFamily

namespace Neighbour {
namespace People {

namespace {

bool Valid(const std::vector<Person>& town, int i) {
    return i >= 0 && static_cast<size_t>(i) < town.size();
}

bool Picked(const std::vector<bool>& selected, int i) {
    return i >= 0 && static_cast<size_t>(i) < selected.size() && selected[static_cast<size_t>(i)];
}

bool AnyPicked(const std::vector<bool>& selected, const std::vector<int>& who) {
    for (int i : who) {
        if (Picked(selected, i)) return true;
    }
    return false;
}

// Every one of `who` picked (false for nobody).
bool AllPicked(const std::vector<bool>& selected, const std::vector<int>& who) {
    if (who.empty()) return false;
    for (int i : who) {
        if (!Picked(selected, i)) return false;
    }
    return true;
}

std::string Called(const std::vector<Person>& town, int i) {
    if (!Valid(town, i) || town[static_cast<size_t>(i)].name.empty()) return "a townsperson";
    return town[static_cast<size_t>(i)].name;
}

const char* Their(const Person& p) {
    return p.gender != 0 ? "his" : "her";
}

int AdultsStaying(const std::vector<Person>& town, const std::vector<bool>& selected) {
    int n = 0;
    for (size_t i = 0; i < town.size(); ++i) {
        if (!town[i].child && !Picked(selected, static_cast<int>(i))) ++n;
    }
    return n;
}

// "without her mother Anna" / "without his parents".
std::string Without(const std::vector<Person>& town, int child, const std::vector<int>& parents) {
    const Person& c = town[static_cast<size_t>(child)];
    if (parents.size() == 1) {
        const Person& p = town[static_cast<size_t>(parents[0])];
        return std::string("without ") + Their(c) + (p.gender != 0 ? " father " : " mother ") +
               Called(town, parents[0]);
    }
    return std::string("without ") + Their(c) + " parents";
}

}  // namespace

std::vector<int> ParentsOf(const std::vector<Person>& town, int index) {
    std::vector<int> out;
    if (!Valid(town, index) || !town[static_cast<size_t>(index)].child) return out;
    const int p = town[static_cast<size_t>(index)].parent;
    if (!Valid(town, p) || p == index) return out;
    out.push_back(p);
    const int s = town[static_cast<size_t>(p)].spouse;
    if (Valid(town, s) && s != index && s != p) out.push_back(s);
    return out;
}

bool Toggle(const std::vector<Person>& town, std::vector<bool>& selected, int index, std::string* why) {
    if (!Valid(town, index)) return false;
    if (selected.size() != town.size()) selected.resize(town.size(), false);
    const size_t at = static_cast<size_t>(index);
    const Person& who = town[at];
    std::string reason;

    if (!who.child) {
        if (!selected[at]) {
            if (AdultsStaying(town, selected) <= 1) {
                reason = "Someone has to stay: " + Called(town, index) + " is the town's last adult.";
            } else {
                selected[at] = true;
                // A child whose parents would all be gone goes with them.
                for (size_t c = 0; c < town.size(); ++c) {
                    const int ci = static_cast<int>(c);
                    if (town[c].child && !selected[c] && AllPicked(selected, ParentsOf(town, ci))) {
                        selected[c] = true;
                    }
                }
                return true;
            }
        } else {
            selected[at] = false;
            // A child with no parent going any more stays.
            for (size_t c = 0; c < town.size(); ++c) {
                const int ci = static_cast<int>(c);
                if (town[c].child && selected[c] && !AnyPicked(selected, ParentsOf(town, ci))) {
                    selected[c] = false;
                }
            }
            return true;
        }
    } else {
        const std::vector<int> parents = ParentsOf(town, index);
        if (!selected[at]) {
            if (AnyPicked(selected, parents)) {
                selected[at] = true;
                return true;
            }
            if (parents.empty()) {
                reason = Called(town, index) + " has no parent in town to go with.";
            } else {
                std::vector<std::string> names;
                for (int p : parents) names.push_back(Called(town, p));
                reason = Called(town, index) + " goes only with a parent: pick " + names[0] +
                         (names.size() > 1 ? " or " + names[1] : std::string()) + " first.";
            }
        } else {
            if (!AllPicked(selected, parents)) {
                selected[at] = false;
                return true;
            }
            reason = Called(town, index) + " can't stay behind " + Without(town, index, parents) + ".";
        }
    }
    if (why != nullptr) *why = reason;
    return false;
}

Plan MakePlan(const std::vector<Person>& town, const std::vector<bool>& selectedIn) {
    Plan plan;
    std::vector<bool> selected = selectedIn;
    selected.resize(town.size(), false);

    int adultsInTown = 0;
    for (size_t i = 0; i < town.size(); ++i) {
        if (!town[i].child) ++adultsInTown;
        if (!selected[i]) continue;
        if (town[i].child) ++plan.children;
        else ++plan.adults;
    }
    if (plan.adults + plan.children == 0) {
        plan.problem = "Nobody is picked yet.";
        return plan;
    }
    if (adultsInTown > 0 && plan.adults >= adultsInTown) {
        plan.problem = "Someone has to stay: keep at least one adult in town.";
    }

    // The children: none goes alone, none stays alone.
    for (size_t c = 0; c < town.size(); ++c) {
        if (!town[c].child) continue;
        const int ci = static_cast<int>(c);
        const std::vector<int> parents = ParentsOf(town, ci);
        if (selected[c] && !AnyPicked(selected, parents) && plan.problem.empty()) {
            plan.problem = Called(town, ci) + " goes only with a parent.";
        }
        if (!selected[c] && AllPicked(selected, parents) && plan.problem.empty()) {
            plan.problem = Called(town, ci) + " can't stay behind " + Without(town, ci, parents) + ".";
        }
    }

    // The households: each picked adult, with a picked spouse in the same one.
    std::vector<int> groupOf(town.size(), -1);
    for (size_t a = 0; a < town.size(); ++a) {
        if (!selected[a] || town[a].child || groupOf[a] >= 0) continue;
        Group g;
        const int index = static_cast<int>(plan.groups.size());
        g.members.push_back(static_cast<int>(a));
        groupOf[a] = index;
        const int s = town[a].spouse;
        if (Valid(town, s) && Picked(selected, s) && !town[static_cast<size_t>(s)].child &&
            groupOf[static_cast<size_t>(s)] < 0) {
            g.members.push_back(s);
            groupOf[static_cast<size_t>(s)] = index;
        }
        plan.groups.push_back(g);
    }
    // ... and each picked child with a parent who goes.
    for (size_t c = 0; c < town.size(); ++c) {
        if (!selected[c] || !town[c].child) continue;
        for (int p : ParentsOf(town, static_cast<int>(c))) {
            const int group = Picked(selected, p) ? groupOf[static_cast<size_t>(p)] : -1;
            if (group >= 0) {
                plan.groups[static_cast<size_t>(group)].members.push_back(static_cast<int>(c));
                break;
            }
        }
    }
    for (const Group& g : plan.groups) {
        if (static_cast<int>(g.members.size()) > kMaxFamily && plan.problem.empty()) {
            plan.problem = "A household of more than " + std::to_string(kMaxFamily) + " can't move at once.";
        }
    }

    // What happens to the families.
    for (size_t a = 0; a < town.size(); ++a) {
        if (!selected[a] || town[a].child) continue;
        const int s = town[a].spouse;
        if (!Valid(town, s) || Picked(selected, s)) continue;
        const Person& spouse = town[static_cast<size_t>(s)];
        const std::string partner = spouse.gender != 0 ? "husband " : "wife ";
        plan.notes.push_back(Called(town, static_cast<int>(a)) + "'s " + partner + Called(town, s) +
                             " stays: they part.");
    }
    for (size_t c = 0; c < town.size(); ++c) {
        if (!town[c].child) continue;
        const std::vector<int> parents = ParentsOf(town, static_cast<int>(c));
        int going = -1;
        int staying = -1;
        for (int p : parents) {
            if (Picked(selected, p)) {
                if (going < 0) going = p;
            } else if (staying < 0) {
                staying = p;
            }
        }
        if (going < 0 || staying < 0) continue;
        const std::string child = Called(town, static_cast<int>(c));
        if (selected[c]) {
            plan.notes.push_back(child + " goes with " + Called(town, going) + "; " + Called(town, staying) +
                                 " stays.");
        } else {
            plan.notes.push_back(child + " stays with " + Called(town, staying) + ".");
        }
    }
    return plan;
}

std::string NameList(const std::vector<std::string>& names, size_t max) {
    if (names.empty()) return std::string();
    const size_t shown = names.size() <= max ? names.size() : (max > 0 ? max : 1);
    const size_t others = names.size() - shown;
    std::string out;
    for (size_t i = 0; i < shown; ++i) {
        if (i > 0) out += (i + 1 == shown && others == 0) ? " and " : ", ";
        out += names[i];
    }
    if (others > 0) out += " and " + std::to_string(others) + (others == 1 ? " other" : " others");
    return out;
}

}  // namespace People
}  // namespace Neighbour
