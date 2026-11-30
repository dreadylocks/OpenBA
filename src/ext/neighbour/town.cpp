// ============================================================================
// src/ext/neighbour/town.cpp -- NOT RETAIL. ext.neighbour's parcels in the town (town.h)
// ============================================================================
// Our own code over the game's objects (the guards are ours to place: none of this is a
// faithful body). Main thread only.
// ============================================================================

#include "ext/neighbour/town.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <new>

#include "Component/AttendanceComponent.h"   // CitizenComponent::school (its InternalPtr's Get)
#include "Component/CharacterComponent.h"
#include "Component/CitizenComponent.h"
#include "Component/CitizenDescription.h"
#include "Component/ComponentDescription.h"
#include "Component/ModelComponent.h"
#include "Component/RawMaterialDescription.h"
#include "Component/ResidenceComponent.h"
#include "Component/StorageComponent.h"
#include "Entity/CitizenBehavior.h"
#include "Entity/ComponentEntity.h"
#include "Entity/EntityList.h"
#include "Game/GameUpdateLoop.h"
#include "Game/Profession.h"
#include "Game/ProfessionList.h"
#include "object/External.h"
#include "system/Filename.h"
#include "system/MemoryAllocator.h"
#include "system/String.h"
#include "ui/StringTable.h"

namespace Neighbour {
namespace Town {

namespace {

CitizenBehavior* TownMgr() {
    GameUpdateLoop* g = GameUpdateLoop::_singleton;
    return g != nullptr ? g->m_citizenList : nullptr;
}

const RawMaterialDescription* RawMaterial(const ComponentDescription* res) {
    return res != nullptr ? res->FindDescription<RawMaterialDescription>() : nullptr;
}

std::string PathOf(const ComponentDescription* res) {
    const System::Filename p = res->GetPath();
    const char* s = p.AsString()._data;
    return s != nullptr ? s : std::string();
}

// Every StorageComponent of the town (townMgr +0x00, the storage entities).
template <class Fn>
void ForEachStorage(Fn fn) {
    CitizenBehavior* tm = TownMgr();
    if (tm == nullptr) return;
    for (int i = 0; i < tm->storageLocations._size; ++i) {
        ComponentEntity* e = tm->storageLocations._data[i].Get();
        if (e == nullptr) continue;
        StorageComponent* st = e->FindComponent<StorageComponent>();
        if (st != nullptr) fn(*st);
    }
}

bool IsChild(const CitizenComponent* c) {
    return c->description != nullptr && c->age < c->description->adultAge;
}

// A citizen still in the town (not queued for removal: EntityList::QueueDestroy marks the entity, bit 10,
// and its OnRemove takes it off the town's lists at once).
bool Present(const CitizenComponent* c) {
    if (c == nullptr) return false;
    const ComponentEntity* e = c->_entity.Get();
    return e != nullptr && ((e->_entityFlags >> 10) & 1) == 0;
}

// Adults first, the oldest first; then the children, the oldest first.
void SortHousehold(std::vector<CitizenComponent*>& members) {
    auto first = [](const CitizenComponent* a, const CitizenComponent* b) {
        if (IsChild(a) != IsChild(b)) return !IsChild(a);
        return a->age > b->age;
    };
    std::stable_sort(members.begin(), members.end(), first);
}

// Their job as the house window's resident list names it (ResidenceUI's row: a child or a pupil by
// that title, an adult by their profession).
std::string WorkOf(const CitizenComponent* c) {
    GameUpdateLoop* g = GameUpdateLoop::_singleton;
    const ProfessionList* list = g != nullptr ? g->m_professionList : nullptr;
    const Profession* prof = nullptr;
    if (IsChild(c) || c->school.Get() != nullptr) {
        if (list != nullptr) {
            prof = c->school.Get() == nullptr ? list->childProfession : list->studentProfession;
        }
    } else {
        prof = c->profession;
    }
    if (prof == nullptr || prof->stringTable == nullptr || prof->stringName._data == nullptr) {
        return std::string();
    }
    const System::String text = prof->stringTable->GetText(prof->stringName);
    return text._data != nullptr ? text._data : std::string();
}

}  // namespace

bool InGame() {
    GameUpdateLoop* g = GameUpdateLoop::_singleton;
    return g != nullptr && g->m_citizenList != nullptr && g->m_entityList != nullptr;
}

std::vector<Stock> ListGoods() {
    std::map<const ComponentDescription*, int> sums;
    ForEachStorage([&](StorageComponent& st) {
        for (int i = 0; i < st.storageSlots._size; ++i) {
            const StorageComponent::Item& it = st.storageSlots._data[i];
            if (it._resource == nullptr || RawMaterial(it._resource) == nullptr) continue;
            const int avail = it._count - it._reserve;
            if (avail > 0) sums[it._resource] += avail;
        }
    });
    std::vector<Stock> out;
    for (const auto& kv : sums) {
        Stock s;
        s.resource = const_cast<ComponentDescription*>(kv.first);
        s.path = PathOf(kv.first);
        s.available = kv.second;
        if (!s.path.empty()) out.push_back(std::move(s));
    }
    std::sort(out.begin(), out.end(), [](const Stock& a, const Stock& b) { return a.path < b.path; });
    return out;
}

std::string DisplayName(const ComponentDescription* res) {
    const RawMaterialDescription* raw = RawMaterial(res);
    if (raw != nullptr && raw->_stringTable != nullptr && raw->_name._data != nullptr) {
        const System::String text = raw->_stringTable->GetText(raw->_name);
        if (text._data != nullptr && text._data[0] != '\0') return text._data;
    }
    if (res == nullptr) return "?";
    std::string path = PathOf(res);
    const size_t slash = path.find_last_of("/\\");
    if (slash != std::string::npos) path = path.substr(slash + 1);
    const size_t dot = path.find('.');
    if (dot != std::string::npos) path = path.substr(0, dot);
    return path;
}

int TakeGoods(const ComponentDescription* res, int count) {
    if (res == nullptr || count <= 0) return 0;
    int taken = 0;
    ForEachStorage([&](StorageComponent& st) {
        if (taken >= count) return;
        const int avail = st.QueryAvailable(res);
        const int take = std::min(avail, count - taken);
        if (take > 0) {
            st.SubtractItem(res, take);
            taken += take;
        }
    });
    return taken;
}

int GiveGoods(const std::string& path, int count) {
    if (count <= 0 || !InGame()) return 0;
    ::Object::ExternalFactory* f = ::Object::ExternalFactory::_singleton;
    if (f == nullptr) return -1;
    ComponentDescription* res = f->FindOrLoadAs<ComponentDescription>(System::Filename(path.c_str()));
    if (!::Object::IsDerivedFromNullSafe(res, ComponentDescription::TypeId()) || RawMaterial(res) == nullptr)
        return -1;
    int given = 0;
    ForEachStorage([&](StorageComponent& st) {
        if (given >= count || !st.AcceptsMaterial(res)) return;
        // The most that fits here: CanAdd is monotonic in the count, so search for it.
        int lo = 0, hi = count - given;
        while (lo < hi) {
            const int mid = lo + (hi - lo + 1) / 2;
            if (st.CanAdd(res, mid)) lo = mid; else hi = mid - 1;
        }
        if (lo > 0) {
            st.AddItem(res, lo);
            given += lo;
        }
    });
    if (given > 0) TownMgr()->RegisterRawMaterial(res);
    return given;
}

std::vector<Citizen> ListPeople() {
    std::vector<Citizen> out;
    CitizenBehavior* tm = TownMgr();
    if (tm == nullptr) return out;
    std::vector<CitizenComponent*> order;
    std::vector<bool> housed;
    std::set<const CitizenComponent*> seen;
    // House by house (townMgr +0x20, the residences), each household in its slot order.
    for (int h = 0; h < tm->residences._size; ++h) {
        ComponentEntity* house = tm->residences._data[h].Get();
        ResidenceComponent* rc = house != nullptr ? house->FindComponent<ResidenceComponent>() : nullptr;
        if (rc == nullptr) continue;
        for (int f = 0; f < rc->residentSlots._size; ++f) {
            const ResidenceComponent::Family& fam = rc->residentSlots._data[f];
            std::vector<CitizenComponent*> members;
            for (int m = 0; m < fam._size; ++m) {
                CitizenComponent* c = fam._data[m].Get();
                if (Present(c) && seen.insert(c).second) members.push_back(c);
            }
            SortHousehold(members);
            order.insert(order.end(), members.begin(), members.end());
            housed.insert(housed.end(), members.size(), true);
        }
    }
    // Then everyone without a home (townMgr +0xA0, every citizen).
    std::vector<CitizenComponent*> homeless;
    for (int i = 0; i < tm->citizens._size; ++i) {
        CitizenComponent* c = tm->citizens._data[i].Get();
        if (Present(c) && seen.insert(c).second) homeless.push_back(c);
    }
    SortHousehold(homeless);
    order.insert(order.end(), homeless.begin(), homeless.end());
    housed.insert(housed.end(), homeless.size(), false);

    std::map<const CitizenComponent*, int> index;
    for (size_t i = 0; i < order.size(); ++i) index[order[i]] = static_cast<int>(i);
    for (size_t i = 0; i < order.size(); ++i) {
        const CitizenComponent* c = order[i];
        Citizen row;
        row.key = c;
        row.person.name = c->name._data != nullptr ? c->name._data : "";
        row.person.age = c->age;
        row.person.gender = c->gender != 0 ? 1 : 0;
        row.person.child = IsChild(c);
        const auto spouse = index.find(c->spouse.Get());
        if (spouse != index.end()) row.person.spouse = spouse->second;
        const auto parent = index.find(c->_parent.Get());
        if (parent != index.end()) row.person.parent = parent->second;
        row.work = WorkOf(c);
        row.housed = housed[i];
        out.push_back(std::move(row));
    }
    return out;
}

std::vector<Household> SendPeople(const std::vector<const void*>& keys, std::string* why) {
    std::vector<Household> out;
    GameUpdateLoop* g = GameUpdateLoop::_singleton;
    if (!InGame()) {
        if (why != nullptr) *why = "No town is running.";
        return out;
    }
    const std::vector<Citizen> town = ListPeople();
    std::vector<People::Person> people;
    std::vector<bool> selected;
    for (const Citizen& c : town) {
        people.push_back(c.person);
        selected.push_back(std::find(keys.begin(), keys.end(), c.key) != keys.end());
    }
    const People::Plan plan = People::MakePlan(people, selected);
    if (!plan.problem.empty()) {
        if (why != nullptr) *why = plan.problem;
        return out;
    }
    for (const People::Group& group : plan.groups) {
        Household h;
        for (int i : group.members) {
            const People::Person& p = people[static_cast<size_t>(i)];
            Member m;
            m.age = p.age;
            m.gender = p.gender;
            m.child = p.child;
            h.members.push_back(m);
            h.names.push_back(p.name);
        }
        out.push_back(std::move(h));
    }
    // Children first: a child whose last parent is removed before it is buried, not moved
    // (CitizenComponent::OnRemove runs inside QueueDestroy).
    for (int pass = 0; pass < 2; ++pass) {
        for (const People::Group& group : plan.groups) {
            for (int i : group.members) {
                if (people[static_cast<size_t>(i)].child != (pass == 0)) continue;
                const void* key = town[static_cast<size_t>(i)].key;
                const CitizenComponent* c = static_cast<const CitizenComponent*>(key);
                ComponentEntity* e = c->_entity.Get();
                if (e != nullptr) g->m_entityList->QueueDestroy(&e);
            }
        }
    }
    return out;
}

// An arriving townsperson's age, kept below the shortest lifespan this game can roll.
// CitizenComponent::Initialize sets the age first and only then rolls the lifespan,
// maxAge = RandFloatTol * desc+0x3c + desc+0x38 (its step 12), and a citizen whose age is at or past
// maxAge dies of old age on its next update. A neighbour's citizen can be older than that (another
// game's data, a long life over there, or a made-up parcel), so it would arrive and die at once. Capped
// at kArrivalAgeShare of the shortest roll, every newcomer has some years left; a younger one keeps
// its age.
constexpr float kArrivalAgeShare = 0.9f;

static float ArrivalAge(const CitizenDescription* desc, float age) {
    if (!(age >= 0.0f)) age = 0.0f;   // also NaN
    if (desc == nullptr) return age;
    const float shortest = desc->maxAge - std::fabs(desc->maxAgeTolerance);
    const float cap = shortest * kArrivalAgeShare;
    if (cap > 0.0f && age > cap) {
        fprintf(stderr, "[Neighbour] an arriving townsperson aged %.2f is past this game's shortest lifespan "
                "(%.2f, adult at %.2f): arrives aged %.2f\n", age, shortest, desc->adultAge, cap);
        return cap;
    }
    return age;
}

int ReceiveFamily(const std::vector<Member>& members, const std::vector<std::string>& names) {
    GameUpdateLoop* g = GameUpdateLoop::_singleton;
    CitizenBehavior* tm = TownMgr();
    if (!InGame() || tm->citizens._size == 0 || members.empty()) return 0;

    // A townsperson: its template (as a birth copies the mother's) and where it stands.
    CitizenComponent* model = nullptr;
    Math::Vector3 pos(0.0f, 0.0f, 0.0f);
    for (int i = 0; i < tm->citizens._size && model == nullptr; ++i) {
        CitizenComponent* c = tm->citizens._data[i].Get();
        if (c == nullptr || c->_entity.Get() == nullptr || c->_entity->_description == nullptr) continue;
        CharacterComponent* ch = c->character.Get();
        ModelComponent* mc = ch != nullptr ? ch->modelComponent.Get() : nullptr;
        if (mc == nullptr) continue;
        pos = mc->transform.translation;
        model = c;
    }
    if (model == nullptr) return 0;
    ComponentDescription* tmpl = model->_entity->_description;
    Profession* prof = g->m_professionList != nullptr ? g->m_professionList->laborerProfession : nullptr;

    CitizenComponent* firstAdult = nullptr;
    CitizenComponent* secondAdult = nullptr;
    int made = 0;
    for (size_t k = 0; k < members.size(); ++k) {
        const Member& m = members[k];
        void* mem = System::MemoryAllocator::MemAlloc(0x48, 8);
        if (mem == nullptr) break;
        ComponentEntity* ent = ::new (mem) ComponentEntity(tmpl);
        CitizenComponent* cit = ent->FindComponent<CitizenComponent>();
        if (cit == nullptr) break;   // never for a citizen's template
        CitizenComponent* parent = m.child ? (secondAdult != nullptr ? secondAdult : firstAdult) : nullptr;
        const float age = ArrivalAge(cit->description, m.age);
        cit->Initialize(&pos, static_cast<uint32_t>(m.gender), m.child ? '\x01' : '\0', age, '\0', parent, prof);
        // The name they had in the neighbour's town (Initialize has just rolled one; an empty one keeps it).
        if (names.size() == members.size() && !names[k].empty()) cit->name = System::String(names[k].c_str());
        Object::InternalPtr<ComponentEntity> reg = ent;
        g->m_entityList->RegisterEntity(&reg, tmpl->_category);
        if (!m.child) {
            if (firstAdult == nullptr) firstAdult = cit;
            else if (secondAdult == nullptr) {
                secondAdult = cit;
                firstAdult->spouse = secondAdult;   // as ImmigrationComponent::Accept pairs them
                secondAdult->spouse = firstAdult;
            }
        }
        ++made;
    }
    return made;
}

}  // namespace Town
}  // namespace Neighbour
