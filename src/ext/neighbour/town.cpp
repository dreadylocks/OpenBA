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

#include "Component/AnimalComponent.h"       // PastureComponent::SpawnLivestock's parent
#include "Component/AttendanceComponent.h"   // CitizenComponent::school (its InternalPtr's Get)
#include "Component/BuildComponent.h"        // a trading post still being built
#include "Component/CharacterComponent.h"
#include "Component/CitizenComponent.h"
#include "Component/CitizenDescription.h"
#include "Component/ComponentDescription.h"
#include "Component/InteractComponent.h"      // a trading post's ground (SpawnPurchasedLivestock)
#include "Component/LivestockComponent.h"
#include "Component/LivestockDescription.h"
#include "Component/ModelComponent.h"
#include "Component/NaturalResourceDescription.h"
#include "Component/PastureComponent.h"
#include "Component/RawMaterialDescription.h"
#include "Component/ResidenceComponent.h"
#include "Component/SelectDescription.h"
#include "Component/StorageComponent.h"
#include "Component/TradeComponent.h"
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

#include "ext/neighbour/farm.h"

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

// The template at `path`, loaded as goods are (both PCs run the same game data); null when this game
// does not know it.
ComponentDescription* Resolve(const std::string& path) {
    ::Object::ExternalFactory* f = ::Object::ExternalFactory::_singleton;
    if (f == nullptr || path.empty()) return nullptr;
    ComponentDescription* res = f->FindOrLoadAs<ComponentDescription>(System::Filename(path.c_str()));
    return ::Object::IsDerivedFromNullSafe(res, ComponentDescription::TypeId()) ? res : nullptr;
}

// A path's file name without its extension: "Template\Sheep.rsc" -> "Sheep".
std::string FileStem(std::string path) {
    const size_t slash = path.find_last_of("/\\");
    if (slash != std::string::npos) path = path.substr(slash + 1);
    const size_t dot = path.find('.');
    if (dot != std::string::npos) path = path.substr(0, dot);
    return path;
}

// A kind the agriculture list may hold: one the farm, orchard and pasture windows can show (they read
// its SelectDescription), and a seed (NaturalResourceDescription) or an animal (LivestockDescription),
// as TradeUI::OnTradeButton tells a bought one apart.
bool IsSeedKind(const ComponentDescription* t) {
    return t != nullptr && t->FindDescription<SelectDescription>() != nullptr &&
           t->FindDescription<NaturalResourceDescription>() != nullptr;
}
bool IsLivestockKind(const ComponentDescription* t) {
    return t != nullptr && t->FindDescription<SelectDescription>() != nullptr &&
           t->FindDescription<LivestockDescription>() != nullptr;
}

bool OnList(const CitizenBehavior* tm, const ComponentDescription* t) {
    for (int i = 0; i < tm->availableFarmTypes._size; ++i) {
        if (tm->availableFarmTypes._data[i] == t) return true;
    }
    return false;
}

// An animal still in the town (not on its way out: EntityList::QueueDestroy marks the entity, bit 10).
ComponentEntity* LiveAnimal(LivestockComponent* lc) {
    ComponentEntity* e = lc != nullptr ? lc->_entity.Get() : nullptr;
    if (e == nullptr || ((e->_entityFlags >> 10) & 1) != 0) return nullptr;
    return e;
}

// Every animal the town keeps: those roaming free (townMgr +0x80), then each pasture's (townMgr +0x90,
// the pastures in operation), each in its list's order. `fn(entity, pastureIndex)`, -1 roaming free.
template <class Fn>
void ForEachAnimal(Fn fn) {
    CitizenBehavior* tm = TownMgr();
    if (tm == nullptr) return;
    for (int i = 0; i < tm->livestock._size; ++i) {
        if (ComponentEntity* e = LiveAnimal(tm->livestock._data[i].Get())) fn(e, -1);
    }
    for (int p = 0; p < tm->pastures._size; ++p) {
        PastureComponent* pc = tm->pastures._data[p].Get();
        if (pc == nullptr) continue;
        for (int i = 0; i < pc->animals._size; ++i) {
            if (ComponentEntity* e = LiveAnimal(pc->animals._data[i].Get())) fn(e, p);
        }
    }
}

// A finished trading post, where a merchant's livestock arrive (SpawnPurchasedLivestock reads its
// ground, the InteractComponent, unguarded). Null when the town has none.
TradeComponent* TradingPost() {
    GameUpdateLoop* g = GameUpdateLoop::_singleton;
    if (g == nullptr || g->m_entityList == nullptr) return nullptr;
    const auto& all = g->m_entityList->masterArray;
    for (int i = 0; i < all._size; ++i) {
        ComponentEntity* e = all._data[i].Get();
        if (e == nullptr || ((e->_entityFlags >> 10) & 1) != 0) continue;
        TradeComponent* trade = e->FindComponent<TradeComponent>();
        if (trade == nullptr || e->FindComponent<InteractComponent>() == nullptr) continue;
        const BuildComponent* build = e->FindComponent<BuildComponent>();
        if (build != nullptr && !build->IsBuildComplete()) continue;
        return trade;
    }
    return nullptr;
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

std::string KindName(const ComponentDescription* tmpl) {
    if (tmpl == nullptr) return "?";
    const SelectDescription* sel = tmpl->FindDescription<SelectDescription>();
    if (sel != nullptr && sel->_stringTable != nullptr && sel->_stringName._data != nullptr) {
        const System::String text = sel->_stringTable->GetText(sel->_stringName);
        if (text._data != nullptr && text._data[0] != '\0') return text._data;
    }
    return FileStem(PathOf(tmpl));
}

std::string KindNameOf(const std::string& path) {
    ComponentDescription* t = Resolve(path);
    return t != nullptr ? KindName(t) : FileStem(path);
}

std::vector<Kind> ListSeeds() {
    std::vector<Kind> out;
    CitizenBehavior* tm = TownMgr();
    if (tm == nullptr) return out;
    for (int i = 0; i < tm->availableFarmTypes._size; ++i) {
        ComponentDescription* t = tm->availableFarmTypes._data[i];
        if (!IsSeedKind(t)) continue;
        Kind k;
        k.tmpl = t;
        k.path = PathOf(t);
        k.name = KindName(t);
        if (!k.path.empty()) out.push_back(std::move(k));
    }
    return out;
}

std::vector<Kind> ListLivestock() {
    std::map<ComponentDescription*, int> counts;
    ForEachAnimal([&](ComponentEntity* e, int) {
        if (e->_description != nullptr) ++counts[e->_description];
    });
    std::vector<Kind> out;
    for (const auto& kv : counts) {
        Kind k;
        k.tmpl = kv.first;
        k.path = PathOf(kv.first);
        k.name = KindName(kv.first);
        k.count = kv.second;
        if (!k.path.empty()) out.push_back(std::move(k));
    }
    std::sort(out.begin(), out.end(), [](const Kind& a, const Kind& b) { return a.name < b.name; });
    return out;
}

int TakeLivestock(const ComponentDescription* tmpl, int count) {
    GameUpdateLoop* g = GameUpdateLoop::_singleton;
    if (tmpl == nullptr || count <= 0 || !InGame()) return 0;
    std::vector<Farm::Animal> herd;
    std::vector<ComponentEntity*> bodies;
    ForEachAnimal([&](ComponentEntity* e, int pen) {
        Farm::Animal a;
        a.kind = e->_description == tmpl ? 0 : 1;
        a.pen = pen;
        herd.push_back(a);
        bodies.push_back(e);
    });
    // Picked first, removed after: each removal takes the animal off the list it was found in
    // (LivestockComponent::OnRemove, inside QueueDestroy).
    std::vector<ComponentEntity*> going;
    for (int i : Farm::PickAnimals(herd, 0, count)) going.push_back(bodies[static_cast<size_t>(i)]);
    for (ComponentEntity* e : going) {
        g->m_entityList->QueueDestroy(&e);   // 0x1400c49d0: as AnimalComponent::Update's old-age death
    }
    return static_cast<int>(going.size());
}

int GiveLivestock(const std::string& path, int count, std::string* waitWhy) {
    if (count <= 0 || !InGame()) return 0;
    ComponentDescription* tmpl = Resolve(path);
    if (!IsLivestockKind(tmpl)) return -1;
    CitizenBehavior* tm = TownMgr();
    // The kind on the town's list first, as a purchase puts it there (TradeUI::OnTradeButton): a
    // pasture can then be set to it, which is where these animals are waiting to go.
    tm->RemoveEntity(tmpl);   // 0x140091a20, the append-if-absent into +0x120

    std::vector<Farm::Pen> pens;
    for (int p = 0; p < tm->pastures._size; ++p) {
        PastureComponent* pc = tm->pastures._data[p].Get();
        Farm::Pen pen;
        if (pc != nullptr && pc->livestockType != nullptr) {
            pen.kind = pc->livestockType == tmpl ? 0 : 1;
            pen.capacity = pc->ComputeCapacity();
            pen.held = pc->animals._size;
        }
        pens.push_back(pen);
    }
    int roaming = 0;
    for (int i = 0; i < tm->livestock._size; ++i) {
        ComponentEntity* e = LiveAnimal(tm->livestock._data[i].Get());
        if (e != nullptr && e->_description == tmpl) ++roaming;
    }
    const int n = std::min(count, Farm::Room(pens, 0, roaming));
    if (n < count && waitWhy != nullptr) {
        *waitWhy = "a pasture for " + KindName(tmpl) + " with room";
    }
    if (n <= 0) return 0;

    if (TradeComponent* post = TradingPost()) {
        post->SpawnPurchasedLivestock(tmpl, static_cast<unsigned int>(n));   // 0x14005ace0, a purchase's
        return n;
    }
    // No trading post: into the pastures themselves, retail's fresh stocking.
    int placed = 0;
    for (int p = 0; p < tm->pastures._size && placed < n; ++p) {
        PastureComponent* pc = tm->pastures._data[p].Get();
        if (pc == nullptr || pc->livestockType != tmpl) continue;
        while (placed < n && pc->animals._size < pc->ComputeCapacity()) {
            const int before = pc->animals._size;
            AnimalComponent* noParent = nullptr;
            pc->SpawnLivestock(&noParent);   // 0x140128670
            if (pc->animals._size == before) break;   // nothing was made (out of memory)
            ++placed;
        }
    }
    return placed;
}

int GiveSeed(const std::string& path) {
    if (!InGame()) return 0;
    ComponentDescription* tmpl = Resolve(path);
    if (!IsSeedKind(tmpl)) return -1;
    CitizenBehavior* tm = TownMgr();
    if (OnList(tm, tmpl)) return 0;
    tm->RemoveEntity(tmpl);   // 0x140091a20, as TradeUI::OnTradeButton gives a bought seed
    return 1;
}

}  // namespace Town
}  // namespace Neighbour
