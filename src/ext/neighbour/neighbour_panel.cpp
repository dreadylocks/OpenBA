// ============================================================================
// src/ext/neighbour/neighbour_panel.cpp -- NOT RETAIL. ext.neighbour: the in-game Neighbor window
// ============================================================================
// Dialog/ExtensionsNeighbour.rsc (our text resource, embedded in the exe). A building's window in
// look and manner (docs/fork/NEIGHBOUR_TOWNS.md sections 17 and 18): the game's title bar with a close
// button and a drag handle, a status line, and four tabs -- Goods (the town's stock, a spinner a
// material, one parcel for all of them; under it the town's seeds, a check box each), Livestock (the
// town's animals by kind, a spinner each), People (the town's citizens to pick from, under the rules of
// people.h) and Chat (the newest lines of the exchange, and a line to type in).
//
// Not modal: the town, the world's clicks and the other windows go on while it is open. N opens and
// closes it (not while a text box has the keys), so does its close button. While the chat line (or
// a spinner's number box) has the keys the game's key bindings are off (the engine's text-input
// latch, EditElement), and Esc or Enter only ends the typing: the latch is held for the rest of that
// frame (HoldLatch), so the toolbar's Esc (the game's menu) does not fire on the same press.
// Otherwise Esc does what it does over a building window: the game's menu.
//
// Every action goes through neighbour.h; the event log says what happened. Standalone code: the
// guards are ours to place.
// ============================================================================

// The runtime type headers first (moddialog.cpp's note: Volume.h's Rectangle).
#include "ui/TextElement.h"
#include "ui/LabelElement.h"
#include "ui/ButtonElement.h"
#include "ui/CheckElement.h"
#include "ui/EditElement.h"
#include "ui/NumberElement.h"
#include "ui/SpinnerElement.h"
#include "ui/ElementDescription.h"
#include "ui/Element.h"
#include "ui/DialogInstance.h"
#include "ui/UserInterface.h"
#include "ui/Dialog.h"
#include "ui/Sprite.h"
#include "ui/SpriteSheet.h"
#include "ui/StringTable.h"
#include "object/External.h"
#include "object/Internal.h"
#include "object/TypeInfo.h"
#include "system/String.h"
#include "system/Filename.h"
#include "system/MemoryAllocator.h"
#include "input/Device.h"
#include "input/Input.h"
#include "video/Device.h"
#include "Component/ComponentDescription.h"
#include "Component/RawMaterialDescription.h"
#include "Component/SelectDescription.h"
#include "Component/ValueDescription.h"
#include "Game/GameUpdateLoop.h"

#include "ext/neighbour/farm.h"
#include "ext/neighbour/neighbour.h"
#include "ext/neighbour/people.h"
#include "ext/neighbour/protocol.h"
#include "ext/neighbour/town.h"
#include "ext/toolbar/toolbar.h"   // SetTableText, Lower

#include <algorithm>
#include <cstdio>
#include <map>
#include <new>
#include <set>
#include <string>
#include <vector>

namespace Neighbour {

namespace {

constexpr const char* kPanelRsc = "Dialog/ExtensionsNeighbour.rsc";
constexpr int kKeyN          = 36;   // Input::KeyTables index of 'N' (kIndexToVirtualKey[36] = 0x4E)
// Device::_keyboard indices (input_key_tables.h), as editelement.cpp's focus drop reads them: Escape,
// the main Return key and the keypad's Enter.
constexpr int kKeyEscape     = 0;
constexpr int kKeyReturn     = 60;
constexpr int kKeyPadEnter   = 93;
constexpr int kRefreshFrames = 30;
constexpr int kTopMargin     = 40;   // where the window first opens: centred, this far below the top

// Dialog templates (ExtensionsNeighbour.rsc `_templates`).
constexpr int32_t kTemplateGoods  = 0;
constexpr int32_t kTemplatePerson = 1;
constexpr int32_t kTemplateLog    = 2;
constexpr int32_t kTemplateAnimal = 3;
constexpr int32_t kTemplateSeed   = 4;

// Element ids. 0 and 1 are the title bar's, as in every building window (ToolUI::OnCreated): the drag
// handle and the close button.
enum : int32_t {
    kIdDrag = 0,
    kIdClose = 1,
    kIdSendChat = 2001,
    kIdSendGoods,
    kIdSendPeople,
    kIdChat,
    kIdSendLivestock,
    kIdGoods0 = 3000,    // + the goods row
    kIdPerson0 = 5000,   // + the people row
    kIdAnimal0 = 7000,   // + the livestock row
    kIdSeed0 = 9000,     // + the seeds row
};
constexpr int     kMaxRows         = 1000;
constexpr UI::EventId kMsgPress      = UI::EventId::LeftPress;      // ToolUI / the extension window: a press on the drag handle
constexpr UI::EventId kMsgRelease    = UI::EventId::LeftRelease;
constexpr UI::EventId kMsgFocusFirst = UI::EventId::DialogLeftPress;      // 8..10: bring the window to the front
constexpr UI::EventId kMsgFocusLast  = UI::EventId::DialogMiddlePress;
constexpr UI::EventId kMsgClick      = UI::EventId::Activated;
// An edit box's typing ended (editelement.cpp), or a spinner stepped.
constexpr UI::EventId kMsgChanged    = UI::EventId::ValueChanged;

// The People tab's family cell holds about this many characters of the small font.
constexpr size_t kFamilyChars = 28;

// The chat log: the newest wrapped rows, oldest at the top.
constexpr int    kLogRows      = 12;
constexpr size_t kLogLineChars = 78;

// Colours (the lobby's, ExtensionsLobby / lobby_panel.cpp, and the event log's chat blue).
constexpr uint32_t kColourText    = 0xFFFFFFFF;
constexpr uint32_t kColourMuted   = 0xFFB4AB9C;
constexpr uint32_t kColourPicked  = 0xFFE8C77D;
constexpr uint32_t kColourGood    = 0xFFA5CF7A;
constexpr uint32_t kColourProblem = 0xFFE8937F;
constexpr uint32_t kColourChat    = 0xFF8FE3FF;

const UI::Dialog* LoadPanel() {
    if (::Object::ExternalFactory::_singleton == nullptr) return nullptr;
    const ::Object::External* ext =
        ::Object::ExternalFactory::_singleton->FindOrLoad(System::Filename(kPanelRsc));
    if (!::Object::IsDerivedFromNullSafe(ext, UI::Dialog::TypeId())) {
        fprintf(stderr, "[Neighbour] %s did not load as a dialog\n", kPanelRsc);
        return nullptr;
    }
    return static_cast<const UI::Dialog*>(ext);
}

template <class T>
T* As(UI::Element* e) {
    return ::Object::IsDerivedFromNullSafe(e, T::TypeId()) ? static_cast<T*>(e) : nullptr;
}

UI::Element* Child(UI::Element* parent, const char* name) {
    return parent != nullptr ? parent->FindElement(System::String(name)).Get() : nullptr;
}

void SetParam(UI::Element* e, const std::string& text) {
    if (UI::TextElement* t = As<UI::TextElement>(e)) t->SetParameter(0, System::String(text.c_str()));
}

void Paint(UI::Element* e, const std::string& text, uint32_t colour) {
    SetParam(e, text);
    if (e != nullptr) e->SetColor(colour);
}

// "1 person" / "3 people"
std::string PeopleCount(int n) {
    return std::to_string(n) + (n == 1 ? " person" : " people");
}

// Breaks `text` into rows of at most `width` characters at spaces (a word longer than a row is cut).
std::vector<std::string> Wrap(const std::string& text, size_t width) {
    std::vector<std::string> rows;
    std::string rest = text;
    while (rest.size() > width) {
        size_t cut = rest.rfind(' ', width);
        if (cut == std::string::npos || cut == 0) cut = width;
        rows.push_back(rest.substr(0, cut));
        rest = rest.substr(cut);
        while (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
    }
    if (!rest.empty() || rows.empty()) rows.push_back(rest);
    return rows;
}

// How a townsperson belongs to their family, for the People tab's last column.
std::string FamilyText(const std::vector<Town::Citizen>& town, size_t i) {
    const People::Person& p = town[i].person;
    auto name = [&town](int k) {
        const std::string& n = town[static_cast<size_t>(k)].person.name;
        return n.empty() ? std::string("someone") : n;
    };
    if (p.spouse >= 0) return std::string(p.gender != 0 ? "Husband of " : "Wife of ") + name(p.spouse);
    if (p.parent >= 0) {
        // Both parents when the cell has room for them (names run to ten letters), else the one the
        // child is linked to: the other's row says whose spouse they are.
        const std::string one = std::string(p.gender != 0 ? "Son of " : "Daughter of ") + name(p.parent);
        const int other = town[static_cast<size_t>(p.parent)].person.spouse;
        const std::string both = other >= 0 ? one + " and " + name(other) : one;
        return both.size() <= kFamilyChars ? both : one;
    }
    if (p.child) return "No parent in town";
    return town[i].housed ? "Single" : "Single, no home yet";
}

// A goods row: the material, and its name as the game shows it (town.h DisplayName), cut for a row.
struct GoodsRow {
    Town::Stock stock;
    std::string name;
};

// The icon the game shows for a crop, orchard or livestock kind (its SelectDescription's, as the farm
// and pasture windows' lists show it).
UI::Sprite KindSprite(const ComponentDescription* tmpl) {
    const SelectDescription* sel = tmpl != nullptr ? tmpl->FindDescription<SelectDescription>() : nullptr;
    if (sel == nullptr || sel->_spriteSheet == nullptr || sel->_spriteName._data == nullptr) return UI::Sprite();
    return UI::Sprite(Object::ExternalPtr<UI::SpriteSheet>(sel->_spriteSheet), sel->_spriteName);
}

void SetKindIcon(UI::Element* label, const ComponentDescription* tmpl) {
    UI::LabelElement* icon = As<UI::LabelElement>(label);
    if (icon == nullptr) return;
    UI::Sprite sprite = KindSprite(tmpl);
    if (sprite.IsValid()) icon->SetSprite(&sprite);
}

class NeighbourWindow;
NeighbourWindow* s_open = nullptr;
int  s_framesToRefresh = 0;
bool s_heldLatch = false;   // HoldLatch's extra hold on the text-input latch, released next frame
bool s_placed = false;      // the window has a place in this game (it opens where it was last)
int  s_x = 0;
int  s_y = 0;

// Gives back HoldLatch's hold.
void ReleaseLatch(::Input::Configuration* cfg) {
    if (cfg != nullptr && cfg->_keyMap != nullptr && cfg->_keyMap->_suspendCount > 0) {
        --cfg->_keyMap->_suspendCount;
    }
    s_heldLatch = false;
}

class NeighbourWindow final : public UI::DialogInstance {
public:
    NeighbourWindow(UI::UserInterface* ui, const UI::Dialog* dialog)
        : UI::DialogInstance(ui, dialog, Object::InternalPtr<UI::DialogInstance>(), nullptr, nullptr, 0) {}
    ~NeighbourWindow() override {
        if (s_open == this) s_open = nullptr;
    }

    void OnOpened() override {
        _sendOnFinish = false;
        s_open = this;
        // The title bar, wired the way ToolUI::OnCreated wires a building window's: the close button (id
        // 1) and the drag handle (borderTitle: id 0, flag 0x10000). The title shows our text.
        Ext::Toolbar::SetTableText(Find("labelTitle"), "NeighbourParam");
        Id("buttonClose", kIdClose);
        if (UI::Element* handle = Find("borderTitle")) {
            handle->SetElementId(kIdDrag);
            handle->SetFlagsOnOff(0x10000, 0);
        }
        Id("buttonSend", kIdSendChat);
        Id("buttonSendGoods", kIdSendGoods);
        Id("buttonSendPeople", kIdSendPeople);
        Id("editChat", kIdChat);
        Id("buttonSendLivestock", kIdSendLivestock);
        _listGoods = Find("listGoods");
        _listSeeds = Find("listSeeds");
        _listAnimals = Find("listLivestock");
        _listPeople = Find("listPeople");
        _listLog = Find("listLog");
        // The Livestock tab shows the icon of an animal the town keeps (the game has no tab icon for
        // livestock; without animals it keeps the stockpile tab's).
        const std::vector<Town::Kind> herd = Town::ListLivestock();
        if (!herd.empty()) SetKindIcon(Find("labelTabLivestock"), herd.front().tmpl);
        Refresh(true);
        fprintf(stderr, "[Neighbour] window opened: %u material(s), %u townspeople\n",
                static_cast<unsigned>(_goods.size()), static_cast<unsigned>(_people.size()));
    }

    void OnClosed() override {
        if (s_open == this) s_open = nullptr;
        _dragging = false;
        UI::DialogInstance::OnClosed();
    }

    void OnElementEvent(Object::InternalPtr<UI::Element>* element, UI::EventId msg, int32_t id, int32_t c,
                        int32_t d, int32_t e, void* userData) override {
        // A building window's manners (ToolUI::OnElementEvent): a press on the title bar starts a drag,
        // a release ends it, a focus event brings the window to the front, the close button closes it.
        if (msg == kMsgPress && id == kIdDrag) {
            _dragging = true;
            _dragOffsetX = c - _upperLeftX;
            _dragOffsetY = d - _upperLeftY;
        } else if (msg == kMsgRelease) {
            _dragging = false;
        } else if (msg >= kMsgFocusFirst && msg <= kMsgFocusLast) {
            Object::InternalPtr<UI::DialogInstance> self(this);
            _ui->BringDialogToFront(&self);
        } else if (msg == kMsgClick) {
            if (id == kIdClose) {
                Close();
                return;
            }
            if (OnClick(id)) Refresh(true);
        } else if (msg == kMsgChanged) {
            if (id == kIdChat) {
                // Enter sends; Esc or a click elsewhere only ends the typing and keeps the text (a
                // half-typed line must not go because the player reached for something else).
                if (_sendOnFinish) SendTyped();
                _sendOnFinish = false;
            } else if (id >= kIdGoods0 && id < kIdGoods0 + kMaxRows) {
                ReadSpinners();
                PaintGoodsNote();
            } else if (id >= kIdAnimal0 && id < kIdAnimal0 + kMaxRows) {
                ReadAnimalSpinners();
                PaintAnimalNote();
            }
        }
        Object::InternalPtr<UI::Element> copy = *element;
        UI::DialogInstance::OnElementEvent(&copy, msg, id, c, d, e, userData);
    }

    // Before the window's elements see this frame's input (DialogInstance::Update): Esc or Enter while
    // a text box has the keys ends the typing there, and the latch is held through the rest of this
    // frame so the press does not reach the game too; then the drag, as ToolUI::OnUpdate.
    void OnUpdate(const System::Time& time) override {
        UI::DialogInstance::OnUpdate(time);
        HoldLatch();
        PlaceOnce();
        if (!_dragging || Input::Configuration::_singleton == nullptr) return;
        const Input::KeyMap* keyMap = Input::Configuration::_singleton->_keyMap;
        const float scale = _ui->_uiScale;
        int x = static_cast<int>(static_cast<float>(keyMap->GetValue(0, 0)) * scale) - _dragOffsetX;
        int y = static_cast<int>(static_cast<float>(keyMap->GetValue(0, 1)) * scale) - _dragOffsetY;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        SetUpperLeft(x, y, false);
        s_x = x;
        s_y = y;
        if (keyMap->GetValue(0, 5) == 0) _dragging = false;
    }

    void Close() {
        Object::InternalPtr<UI::DialogInstance> self(this);
        _ui->CloseDialog(&self);
        if (s_open == this) s_open = nullptr;
    }

    void Refresh(bool force) {
        PaintStatus();
        RefreshSeeds(force);
        RefreshGoods(force);
        RefreshAnimals(force);
        RefreshPeople(force);
        RefreshLog(force);
    }

private:
    UI::Element* Find(const char* name) { return FindElement(System::String(name)).Get(); }
    void Id(const char* name, int32_t id) {
        if (UI::Element* el = Find(name)) el->SetElementId(id);
        else fprintf(stderr, "[Neighbour] window: no element %s\n", name);
    }
    UI::EditElement* Edit() { return As<UI::EditElement>(Find("editChat")); }

    // The engine's text-input latch (Input::KeyMap::_suspendCount, held by a focused edit box): Esc,
    // Return or Enter drops the box's focus during this frame's element update, and with it the latch,
    // before the windows behind this one (the toolbar: Esc is the game's menu) and the game's own key
    // bindings read the same press. One more hold, released by PanelPollHotkey next frame, keeps them
    // deaf to it. Enter in the chat line also marks the line to be sent when its typing ends.
    void HoldLatch() {
        const ::Input::Device* dev = ::Input::Device::_singleton;
        ::Input::Configuration* cfg = ::Input::Configuration::_singleton;
        if (dev == nullptr || cfg == nullptr || cfg->_keyMap == nullptr || s_heldLatch) return;
        if (cfg->_keyMap->_suspendCount <= 0) return;
        const bool esc = dev->_keyboard[kKeyEscape].pressed != 0;
        const bool enter =
            dev->_keyboard[kKeyReturn].pressed != 0 || dev->_keyboard[kKeyPadEnter].pressed != 0;
        if (!esc && !enter) return;
        ++cfg->_keyMap->_suspendCount;
        s_heldLatch = true;
        UI::EditElement* edit = Edit();
        if (enter && edit != nullptr && edit->IsActive()) _sendOnFinish = true;
        if (esc) _sendOnFinish = false;
    }

    // The first time a game shows the window it opens centred near the top of the screen, as a
    // building's window opens above the building; after that where the player last dragged it.
    void PlaceOnce() {
        if (s_placed) return;
        UI::Element* root = _root.Get();
        const ::Video::Device* video = ::Video::Device::_singleton;
        if (root == nullptr || video == nullptr || root->GetLayoutWidth() <= 0) return;
        const int screen = static_cast<int>(static_cast<float>(video->backBufferWidth) * _ui->_uiScale);
        s_x = std::max(0, (screen - root->GetLayoutWidth()) / 2);
        s_y = kTopMargin;
        s_placed = true;
        SetUpperLeft(s_x, s_y, false);
    }

    bool OnClick(int32_t id) {
        if (id == kIdSendChat) {
            SendTyped();
            return true;
        }
        if (id == kIdSendGoods) {
            SendSelectedGoods();
            return true;
        }
        if (id == kIdSendPeople) {
            SendSelectedPeople();
            return true;
        }
        if (id == kIdSendLivestock) {
            SendSelectedAnimals();
            return true;
        }
        if (id >= kIdPerson0 && id < kIdPerson0 + kMaxRows) {
            TogglePerson(static_cast<size_t>(id - kIdPerson0));
            return true;
        }
        if (id >= kIdSeed0 && id < kIdSeed0 + kMaxRows) {
            ToggleSeed(static_cast<size_t>(id - kIdSeed0));
            return true;
        }
        return false;
    }

    // ---- status -------------------------------------------------------------------------------
    void PaintStatus() {
        const Status st = GetStatus();
        std::string line;
        uint32_t colour = kColourMuted;
        if (!st.serverSet) {
            line = "No relay is set (neighbour.server in settings.cfg): nothing can be sent.";
            colour = kColourProblem;
        } else if (!st.connected) {
            line = "Connecting to the neighbor relay...";
        } else if (!st.joined) {
            line = "Joining the room \"" + st.room + "\"...";
        } else if (st.peer.empty()) {
            line = "You are " + st.name + " in the room \"" + st.room + "\". No neighbor has joined yet.";
        } else if (st.peerOnline) {
            line = st.peer + " is here: what you send arrives at once.";
            colour = kColourGood;
        } else {
            line = st.peer + " is away: what you send waits for them.";
            colour = kColourPicked;
        }
        if (st.unsent > 0) line += " " + std::to_string(st.unsent) + " not yet sent.";
        if (st.waitingAnimals > 0) {
            line += " " + std::to_string(st.waitingAnimals) +
                    (st.waitingAnimals == 1 ? " animal waits" : " animals wait") + " for a pasture.";
        } else if (st.waiting > 0) {
            line += " " + std::to_string(st.waiting) + " waiting for room in storage.";
        }
        Paint(Find("textStatus"), line, colour);
        _peer = st.peer.empty() ? std::string("your neighbor") : st.peer;
        const std::string title = st.peer.empty() ? std::string("Neighbor towns") : "Neighbor: " + st.peer;
        SetParam(Find("labelTitle"), title);
    }

    // ---- goods --------------------------------------------------------------------------------
    // Rows are made as they are first needed and re-labelled after (the lobby's room list); a row
    // past the list is hidden.
    UI::Element* Row(std::vector<Object::InternalPtr<UI::Element>>& rows, UI::Element* list, int32_t tpl,
                     size_t slot) {
        while (rows.size() <= slot && list != nullptr && rows.size() < static_cast<size_t>(kMaxRows)) {
            Object::ExternalPtr<UI::ElementDescription> desc = _dialog->GetTemplate(tpl);
            if (desc.Get() == nullptr) break;
            Object::InternalPtr<UI::Element> row;
            desc->CreateInstance(&row, _dialog);
            if (row.Get() == nullptr) break;
            list->AddChild(&row);
            rows.push_back(row);
            OnRowMade(tpl, row.Get(), rows.size() - 1);
        }
        return slot < rows.size() ? rows[slot].Get() : nullptr;
    }

    void OnRowMade(int32_t tpl, UI::Element* row, size_t slot) {
        const int32_t n = static_cast<int32_t>(slot);
        if (tpl == kTemplateGoods) {
            if (UI::SpinnerElement* s = As<UI::SpinnerElement>(Child(row, "spinnerGoods"))) {
                s->SetElementId(kIdGoods0 + n);
            }
        } else if (tpl == kTemplatePerson) {
            if (UI::Element* check = Child(row, "checkPerson")) check->SetElementId(kIdPerson0 + n);
            UI::Element* name = Child(row, "textPersonName");
            if (name != nullptr && _nameColour == 0) _nameColour = name->_color;
        } else if (tpl == kTemplateAnimal) {
            if (UI::SpinnerElement* s = As<UI::SpinnerElement>(Child(row, "spinnerLivestock"))) {
                s->SetElementId(kIdAnimal0 + n);
            }
        } else if (tpl == kTemplateSeed) {
            if (UI::Element* check = Child(row, "checkSeed")) check->SetElementId(kIdSeed0 + n);
        }
    }

    void RefreshGoods(bool force) {
        ReadSpinners();
        std::vector<GoodsRow> goods;
        for (const Town::Stock& s : Town::ListGoods()) {
            GoodsRow g;
            g.stock = s;
            g.name = Sanitize(Town::DisplayName(s.resource), 40);
            goods.push_back(g);
        }
        std::stable_sort(goods.begin(), goods.end(), [](const GoodsRow& a, const GoodsRow& b) {
            return Ext::Toolbar::Lower(a.name.c_str()) < Ext::Toolbar::Lower(b.name.c_str());
        });
        bool same = !force && goods.size() == _goods.size();
        for (size_t i = 0; same && i < goods.size(); ++i) same = goods[i].stock.path == _goods[i].stock.path;
        _goods = goods;

        for (size_t slot = 0; slot < std::max(_goods.size(), _goodsRows.size()); ++slot) {
            UI::Element* row = slot < _goods.size() ? Row(_goodsRows, _listGoods, kTemplateGoods, slot)
                                                    : _goodsRows[slot].Get();
            if (row == nullptr) continue;
            if (slot >= _goods.size()) {
                row->Hide(true);
                continue;
            }
            row->Hide(false);
            const GoodsRow& g = _goods[slot];
            if (!same) {
                UI::Element* label = Child(row, "labelGoods");
                SetParam(label, g.name);
                ComponentDescription* res = g.stock.resource;
                const RawMaterialDescription* raw =
                    res != nullptr ? res->FindDescription<RawMaterialDescription>() : nullptr;
                // The small icon the Town Hall's Inventory tab shows (the material's ValueDescription), else
                // the material's own small or full-size one.
                if (UI::LabelElement* icon = As<UI::LabelElement>(label)) {
                    const ValueDescription* value =
                        res != nullptr ? res->FindDescription<ValueDescription>() : nullptr;
                    UI::Sprite sprite;
                    if (value != nullptr && value->_sprite != nullptr && value->_name._data != nullptr) {
                        sprite = UI::Sprite(Object::ExternalPtr<UI::SpriteSheet>(value->_sprite),
                                            value->_name);
                    }
                    if (!sprite.IsValid() && raw != nullptr && raw->_spriteSheet != nullptr) {
                        const char* smallName = raw->_nameSmall._data;
                        const bool small = smallName != nullptr && smallName[0] != '\0';
                        sprite = UI::Sprite(Object::ExternalPtr<UI::SpriteSheet>(raw->_spriteSheet),
                                            small ? raw->_nameSmall : raw->_name);
                    }
                    if (sprite.IsValid()) icon->SetSprite(&sprite);
                }
            }
            if (UI::NumberElement* n = As<UI::NumberElement>(Child(row, "numberGoodsStock"))) {
                n->SetValue(g.stock.available);
            }
            UI::SpinnerElement* spin = As<UI::SpinnerElement>(Child(row, "spinnerGoods"));
            if (spin == nullptr) continue;
            const int max = g.stock.available;
            if (!same || spin->GetMaxValue() != max) {
                spin->SetMinMax(0, max);
                // The Trading Post's steps (TradeUI's SetSpinnerIncrement), and bigger ones for a big stock.
                spin->SetIncrement(max < 21 ? 1 : (max < 51 ? 5 : (max < 201 ? 10 : 25)));
            }
            int& want = _wanted[g.stock.path];
            if (want > max) want = max;
            if (want < 0) want = 0;
            if (spin->GetValue() != want) spin->SetValue(want);
        }
        PaintGoodsNote();
    }

    // The spinners are where the player sets amounts: their values into _wanted, by material.
    void ReadSpinners() {
        for (size_t slot = 0; slot < _goods.size() && slot < _goodsRows.size(); ++slot) {
            UI::SpinnerElement* spin = As<UI::SpinnerElement>(Child(_goodsRows[slot].Get(), "spinnerGoods"));
            if (spin != nullptr) _wanted[_goods[slot].stock.path] = spin->GetValue();
        }
    }

    std::vector<std::pair<const ComponentDescription*, int>> WantedGoods(std::string* text) const {
        std::vector<std::pair<const ComponentDescription*, int>> out;
        std::vector<std::string> parts;
        for (const GoodsRow& g : _goods) {
            const auto it = _wanted.find(g.stock.path);
            const int n = it != _wanted.end() ? std::min(it->second, g.stock.available) : 0;
            if (n <= 0) continue;
            out.emplace_back(g.stock.resource, n);
            parts.push_back(std::to_string(n) + " " + g.name);
        }
        if (text != nullptr) *text = People::NameList(parts, 3);
        return out;
    }

    // What the Goods tab's button sends: the goods set above 0, then the seeds picked ("20 Wood, 5 Stone
    // and Wheat seeds").
    std::string GoodsAndSeedsText(const std::string& goodsList) const {
        std::vector<std::string> seeds;
        for (const Town::Kind& k : _seeds) {
            if (_seedPicked.count(k.path) != 0) seeds.push_back(k.name);
        }
        if (seeds.empty()) return goodsList;
        const std::string seedText = People::NameList(seeds, 3) + (seeds.size() == 1 ? " seed" : " seeds");
        return goodsList.empty() ? seedText : goodsList + " and " + seedText;
    }

    std::vector<const ComponentDescription*> WantedSeeds() const {
        std::vector<const ComponentDescription*> out;
        for (const Town::Kind& k : _seeds) {
            if (_seedPicked.count(k.path) != 0) out.push_back(k.tmpl);
        }
        return out;
    }

    void PaintGoodsNote() {
        std::string list;
        const auto wanted = WantedGoods(&list);
        const auto seeds = WantedSeeds();
        UI::Element* button = Find("buttonSendGoods");
        if (button != nullptr) {
            button->Enable((!wanted.empty() && wanted.size() <= static_cast<size_t>(kMaxParcelLines)) ||
                           (wanted.empty() && !seeds.empty()));
        }
        if (!_goodsResult.empty()) {
            Paint(Find("textGoodsNote"), _goodsResult, _goodsResultColour);
        } else if (_goods.empty() && _seeds.empty()) {
            Paint(Find("textGoodsNote"), "Your storage is empty.", kColourMuted);
        } else if (wanted.empty() && seeds.empty()) {
            Paint(Find("textGoodsNote"), "Set how many of each to send, or pick seeds.", kColourMuted);
        } else if (wanted.size() > static_cast<size_t>(kMaxParcelLines)) {
            Paint(Find("textGoodsNote"), "At most " + std::to_string(kMaxParcelLines) + " kinds at once.",
                  kColourProblem);
        } else {
            Paint(Find("textGoodsNote"), "To " + _peer + ": " + GoodsAndSeedsText(list) + ".", kColourText);
        }
    }

    void SendSelectedGoods() {
        ReadSpinners();
        std::string list;
        const auto wanted = WantedGoods(&list);
        const auto seeds = WantedSeeds();
        const std::string sent = GoodsAndSeedsText(list);
        std::string why;
        if (!wanted.empty()) why = SendGoods(wanted);
        if (why.empty() && !seeds.empty()) {
            why = SendSeeds(seeds);
            if (why.empty()) _seedPicked.clear();
        }
        if (why.empty()) {
            _goodsResult = "Sent " + sent + ".";
            _goodsResultColour = kColourGood;
            // Every spinner back to 0 (they are what RefreshGoods reads first).
            for (size_t slot = 0; slot < _goods.size() && slot < _goodsRows.size(); ++slot) {
                UI::Element* row = _goodsRows[slot].Get();
                if (UI::SpinnerElement* spin = As<UI::SpinnerElement>(Child(row, "spinnerGoods"))) {
                    spin->SetValue(0);
                }
            }
            _wanted.clear();
        } else {
            _goodsResult = why;
            _goodsResultColour = kColourProblem;
        }
        _goodsResultFrames = 0;
        RefreshSeeds(true);
        RefreshGoods(true);
    }

    // ---- seeds (the Goods tab's second list) -------------------------------------------------------
    // The town's crop and orchard kinds the neighbour lacks (all of them while its list is not known),
    // a check box each; the Goods tab's button sends the picked ones in one seeds parcel.
    void RefreshSeeds(bool force) {
        std::vector<std::string> theirs;
        const bool known = PeerSeeds(&theirs);
        const std::vector<Town::Kind> ours = Town::ListSeeds();
        std::vector<std::string> ourPaths;
        for (const Town::Kind& k : ours) ourPaths.push_back(k.path);
        const std::vector<std::string> offer = Farm::SeedsToOffer(ourPaths, theirs, known);
        std::vector<Town::Kind> seeds;
        for (const std::string& path : offer) {
            for (const Town::Kind& k : ours) {
                if (k.path == path) {
                    seeds.push_back(k);
                    break;
                }
            }
        }
        bool same = !force && seeds.size() == _seeds.size() && known == _seedsKnown && _peer == _seedsPeer;
        for (size_t i = 0; same && i < seeds.size(); ++i) same = seeds[i].path == _seeds[i].path;
        if (same) return;
        _seeds = seeds;
        _seedsKnown = known;
        _seedsPeer = _peer;
        // A pick of a seed no longer offered (the neighbour has it now) goes.
        std::set<std::string> still;
        for (const Town::Kind& k : _seeds) {
            if (_seedPicked.count(k.path) != 0) still.insert(k.path);
        }
        _seedPicked.swap(still);

        std::string head;
        if (!known) {
            head = "Seeds: all of yours (what " + _peer + " has is not known; they keep what they have)";
        } else if (_seeds.empty()) {
            head = "Seeds: " + _peer + " has every kind you have";
        } else {
            head = "Seeds " + _peer + " does not have (you keep yours)";
        }
        SetParam(Find("headSeeds"), head);
        PaintSeeds();
    }

    void PaintSeeds() {
        for (size_t slot = 0; slot < std::max(_seeds.size(), _seedRows.size()); ++slot) {
            UI::Element* row = slot < _seeds.size() ? Row(_seedRows, _listSeeds, kTemplateSeed, slot)
                                                    : _seedRows[slot].Get();
            if (row == nullptr) continue;
            if (slot >= _seeds.size()) {
                row->Hide(true);
                continue;
            }
            row->Hide(false);
            const Town::Kind& k = _seeds[slot];
            const bool picked = _seedPicked.count(k.path) != 0;
            if (UI::CheckElement* check = As<UI::CheckElement>(Child(row, "checkSeed"))) {
                check->_checked = picked ? 1 : 0;
            }
            UI::Element* label = Child(row, "labelSeed");
            SetParam(label, Sanitize(k.name, 40));
            SetKindIcon(label, k.tmpl);
        }
        PaintGoodsNote();
    }

    void ToggleSeed(size_t slot) {
        if (slot >= _seeds.size()) return;
        const std::string& path = _seeds[slot].path;
        if (_seedPicked.count(path) != 0) _seedPicked.erase(path);
        else _seedPicked.insert(path);
        _goodsResult.clear();
        PaintSeeds();
    }

    // ---- livestock ----------------------------------------------------------------------------------
    // The town's animals by kind, in its pastures and roaming free (town.h ListLivestock): the goods
    // rows' icon, count and spinner. Every kind set above 0 goes in one livestock parcel.
    void RefreshAnimals(bool force) {
        ReadAnimalSpinners();
        const std::vector<Town::Kind> animals = Town::ListLivestock();
        bool same = !force && animals.size() == _animals.size();
        for (size_t i = 0; same && i < animals.size(); ++i) same = animals[i].path == _animals[i].path;
        _animals = animals;
        for (size_t slot = 0; slot < std::max(_animals.size(), _animalRows.size()); ++slot) {
            UI::Element* row = slot < _animals.size() ? Row(_animalRows, _listAnimals, kTemplateAnimal, slot)
                                                      : _animalRows[slot].Get();
            if (row == nullptr) continue;
            if (slot >= _animals.size()) {
                row->Hide(true);
                continue;
            }
            row->Hide(false);
            const Town::Kind& k = _animals[slot];
            if (!same) {
                UI::Element* label = Child(row, "labelLivestock");
                SetParam(label, Sanitize(k.name, 40));
                SetKindIcon(label, k.tmpl);
            }
            if (UI::NumberElement* n = As<UI::NumberElement>(Child(row, "numberLivestockCount"))) n->SetValue(k.count);
            UI::SpinnerElement* spin = As<UI::SpinnerElement>(Child(row, "spinnerLivestock"));
            if (spin == nullptr) continue;
            if (!same || spin->GetMaxValue() != k.count) {
                spin->SetMinMax(0, k.count);
                spin->SetIncrement(k.count < 21 ? 1 : 5);
            }
            int& want = _animalWanted[k.path];
            if (want > k.count) want = k.count;
            if (want < 0) want = 0;
            if (spin->GetValue() != want) spin->SetValue(want);
        }
        PaintAnimalNote();
    }

    void ReadAnimalSpinners() {
        for (size_t slot = 0; slot < _animals.size() && slot < _animalRows.size(); ++slot) {
            UI::SpinnerElement* spin = As<UI::SpinnerElement>(Child(_animalRows[slot].Get(), "spinnerLivestock"));
            if (spin != nullptr) _animalWanted[_animals[slot].path] = spin->GetValue();
        }
    }

    std::vector<std::pair<const ComponentDescription*, int>> WantedAnimals(std::string* text) const {
        std::vector<std::pair<const ComponentDescription*, int>> out;
        std::vector<std::string> parts;
        for (const Town::Kind& k : _animals) {
            const auto it = _animalWanted.find(k.path);
            const int n = it != _animalWanted.end() ? std::min(it->second, k.count) : 0;
            if (n <= 0) continue;
            out.emplace_back(k.tmpl, n);
            parts.push_back(std::to_string(n) + " " + Sanitize(k.name, 40));
        }
        if (text != nullptr) *text = People::NameList(parts, 3);
        return out;
    }

    void PaintAnimalNote() {
        std::string list;
        const auto wanted = WantedAnimals(&list);
        if (UI::Element* button = Find("buttonSendLivestock")) {
            button->Enable(!wanted.empty() && wanted.size() <= static_cast<size_t>(kMaxParcelLines));
        }
        Paint(Find("textLivestockWhy"),
              "They leave your town now, and wait at " + _peer + "'s until a pasture there has room for them.",
              kColourMuted);
        if (!_animalResult.empty()) {
            Paint(Find("textLivestockNote"), _animalResult, _animalResultColour);
        } else if (_animals.empty()) {
            Paint(Find("textLivestockNote"), "Your town keeps no animals.", kColourMuted);
        } else if (wanted.empty()) {
            Paint(Find("textLivestockNote"), "Set how many of each to send.", kColourMuted);
        } else {
            Paint(Find("textLivestockNote"), "To " + _peer + ": " + list + ".", kColourText);
        }
    }

    void SendSelectedAnimals() {
        ReadAnimalSpinners();
        std::string list;
        const auto wanted = WantedAnimals(&list);
        const std::string why = SendLivestock(wanted);
        if (why.empty()) {
            _animalResult = "Sent " + list + ".";
            _animalResultColour = kColourGood;
            for (size_t slot = 0; slot < _animals.size() && slot < _animalRows.size(); ++slot) {
                UI::Element* row = _animalRows[slot].Get();
                if (UI::SpinnerElement* spin = As<UI::SpinnerElement>(Child(row, "spinnerLivestock"))) {
                    spin->SetValue(0);
                }
            }
            _animalWanted.clear();
        } else {
            _animalResult = why;
            _animalResultColour = kColourProblem;
        }
        _animalResultFrames = 0;
        RefreshAnimals(true);
    }

    // ---- people -------------------------------------------------------------------------------
    // Picked: the row's key, and still the person picked there. A citizen who died and whose memory a
    // newborn took between two refreshes is not the person the player picked.
    bool Picked(const Town::Citizen& c) const {
        auto it = _picked.find(c.key);
        return it != _picked.end() && it->second == c.person.name;
    }

    std::vector<bool> Selection() const {
        std::vector<bool> out;
        for (const Town::Citizen& c : _people) out.push_back(Picked(c));
        return out;
    }

    std::vector<People::Person> Persons() const {
        std::vector<People::Person> out;
        for (const Town::Citizen& c : _people) out.push_back(c.person);
        return out;
    }

    void TogglePerson(size_t slot) {
        if (slot >= _people.size()) return;
        std::vector<bool> selected = Selection();
        std::string why;
        if (People::Toggle(Persons(), selected, static_cast<int>(slot), &why)) {
            _picked.clear();
            for (size_t i = 0; i < _people.size(); ++i) {
                if (selected[i]) _picked[_people[i].key] = _people[i].person.name;
            }
            _peopleWhy.clear();
        } else {
            _peopleWhy = why;
        }
        _peopleResult.clear();
        PaintPeople();
    }

    void RefreshPeople(bool force) {
        std::vector<Town::Citizen> people = Town::ListPeople();
        bool same = !force && people.size() == _people.size();
        for (size_t i = 0; same && i < people.size(); ++i) {
            const int years = static_cast<int>(people[i].person.age * 5.0f);
            const int shown = static_cast<int>(_people[i].person.age * 5.0f);
            same = people[i].key == _people[i].key && people[i].work == _people[i].work &&
                   people[i].person.spouse == _people[i].person.spouse && years == shown &&
                   people[i].housed == _people[i].housed && people[i].person.name == _people[i].person.name &&
                   people[i].person.parent == _people[i].person.parent;
        }
        if (same) return;
        _people = std::move(people);
        // Someone picked who has left the town since (moved, died) is no longer picked.
        std::map<const void*, std::string> still;
        for (const Town::Citizen& c : _people) {
            if (Picked(c)) still[c.key] = c.person.name;
        }
        _picked.swap(still);
        PaintPeople();
    }

    void PaintPeople() {
        const std::vector<bool> selected = Selection();
        for (size_t slot = 0; slot < std::max(_people.size(), _peopleRows.size()); ++slot) {
            UI::Element* row = slot < _people.size() ? Row(_peopleRows, _listPeople, kTemplatePerson, slot)
                                                     : _peopleRows[slot].Get();
            if (row == nullptr) continue;
            if (slot >= _people.size()) {
                row->Hide(true);
                continue;
            }
            row->Hide(false);
            const Town::Citizen& c = _people[slot];
            const bool picked = selected[slot];
            if (UI::CheckElement* check = As<UI::CheckElement>(Child(row, "checkPerson"))) {
                check->_checked = picked ? 1 : 0;
            }
            const std::string name = c.person.name.empty() ? std::string("?") : Sanitize(c.person.name, 16);
            Paint(Child(row, "textPersonName"), name,
                  picked ? kColourPicked : (_nameColour != 0 ? _nameColour : kColourText));
            const bool male = c.person.gender != 0;
            if (UI::Element* f = Child(row, "imageFemale")) f->SetFlagsOnOff(male ? 1u : 0u, male ? 0u : 1u);
            if (UI::Element* m = Child(row, "imageMale")) m->SetFlagsOnOff(male ? 0u : 1u, male ? 1u : 0u);
            SetParam(Child(row, "textPersonAge"), std::to_string(static_cast<int>(c.person.age * 5.0f)));
            SetParam(Child(row, "textPersonWork"), Sanitize(c.work, 18));
            SetParam(Child(row, "textPersonFamily"), Sanitize(FamilyText(_people, slot), 30));
        }

        const People::Plan plan = People::MakePlan(Persons(), selected);
        const int going = plan.adults + plan.children;
        // The line under the list: why the last click was refused, else what goes wrong, else what
        // happens to the families (at most two sentences).
        std::string why;
        uint32_t whyColour = kColourMuted;
        if (!_peopleWhy.empty()) {
            why = _peopleWhy;
            whyColour = kColourProblem;
        } else if (going > 0 && !plan.problem.empty()) {
            why = plan.problem;
            whyColour = kColourProblem;
        } else {
            for (size_t i = 0; i < plan.notes.size() && i < 2; ++i) why += (i > 0 ? " " : "") + plan.notes[i];
            if (plan.notes.size() > 2) why += " ...";
        }
        Paint(Find("textPeopleWhy"), why, whyColour);

        std::string note;
        uint32_t noteColour = kColourMuted;
        if (!_peopleResult.empty()) {
            note = _peopleResult;
            noteColour = _peopleResultColour;
        } else if (going == 0) {
            note = "Pick who moves to " + _peer + ".";
        } else {
            std::vector<std::string> names;
            for (size_t i = 0; i < _people.size(); ++i) {
                if (selected[i]) names.push_back(_people[i].person.name);
            }
            note = People::NameList(names, 3);
            noteColour = kColourText;
        }
        Paint(Find("textPeopleNote"), note, noteColour);
        SetParam(Find("captionSendPeople"), going > 0 ? "Send " + PeopleCount(going) : std::string("Send"));
        if (UI::Element* button = Find("buttonSendPeople")) button->Enable(going > 0 && plan.problem.empty());
    }

    void SendSelectedPeople() {
        RefreshPeople(true);   // the town as it is this frame: who was picked and is still here
        std::vector<const void*> keys;
        std::vector<std::string> names;
        for (const Town::Citizen& c : _people) {
            if (!Picked(c)) continue;
            keys.push_back(c.key);
            names.push_back(c.person.name);
        }
        const std::string why = SendPeople(keys);
        if (why.empty()) {
            _peopleResult = People::NameList(names, 3) + (names.size() == 1 ? " is" : " are") +
                            " on the way to " + _peer + ".";
            _peopleResultColour = kColourGood;
            _picked.clear();
        } else {
            _peopleResult = why;
            _peopleResultColour = kColourProblem;
        }
        _peopleWhy.clear();
        _peopleResultFrames = 0;
        RefreshPeople(true);
    }

    // ---- chat ---------------------------------------------------------------------------------
    void RefreshLog(bool force) {
        const std::vector<LogLine> lines = RecentLog(kLogRows);
        std::vector<std::pair<std::string, uint32_t>> rows;
        for (const LogLine& l : lines) {
            uint32_t colour = kColourMuted;   // a parcel
            if (l.who == LogLine::Who::Them) colour = kColourChat;
            if (l.who == LogLine::Who::Us) colour = kColourText;
            for (const std::string& r : Wrap(Sanitize(l.text, 400), kLogLineChars)) {
                rows.emplace_back(r, colour);
            }
        }
        if (rows.empty()) rows.emplace_back("Nothing said yet. Type below and press Enter.", kColourMuted);
        if (rows.size() > static_cast<size_t>(kLogRows)) rows.erase(rows.begin(), rows.end() - kLogRows);
        if (!force && rows == _logShown) return;
        _logShown = rows;
        for (size_t slot = 0; slot < std::max(rows.size(), _logRows.size()); ++slot) {
            UI::Element* row =
                slot < rows.size() ? Row(_logRows, _listLog, kTemplateLog, slot) : _logRows[slot].Get();
            if (row == nullptr) continue;
            if (slot >= rows.size()) {
                row->Hide(true);
                continue;
            }
            row->Hide(false);
            Paint(row, rows[slot].first, rows[slot].second);
        }
    }

    void SendTyped() {
        UI::EditElement* edit = Edit();
        if (edit == nullptr || edit->GetText()._data == nullptr) return;
        const std::string text = Sanitize(edit->GetText()._data, kMaxChatChars);
        if (text.empty()) return;
        SendChat(text);
        edit->SetText(System::String(""));
        RefreshLog(true);
    }

public:
    // A sent line or a refusal stays a few seconds, then the tab's own hint comes back.
    void Age() {
        constexpr int kResultRefreshes = 10;   // ~5 s of refreshes
        if (!_goodsResult.empty() && ++_goodsResultFrames > kResultRefreshes) {
            _goodsResult.clear();
            PaintGoodsNote();
        }
        if (!_animalResult.empty() && ++_animalResultFrames > kResultRefreshes) {
            _animalResult.clear();
            PaintAnimalNote();
        }
        if ((!_peopleResult.empty() || !_peopleWhy.empty()) && ++_peopleResultFrames > kResultRefreshes) {
            _peopleResult.clear();
            _peopleWhy.clear();
            PaintPeople();
        }
    }

private:
    UI::Element* _listGoods = nullptr;    // owned by the dialog's element tree
    UI::Element* _listSeeds = nullptr;
    UI::Element* _listAnimals = nullptr;
    UI::Element* _listPeople = nullptr;
    UI::Element* _listLog = nullptr;
    std::vector<Object::InternalPtr<UI::Element>> _goodsRows, _seedRows, _animalRows, _peopleRows, _logRows;

    std::vector<Town::Kind>    _seeds;        // offered: ours the neighbour lacks (all while not known)
    bool                       _seedsKnown = false;
    std::string                _seedsPeer;    // the name the heading was written with
    std::set<std::string>      _seedPicked;   // by path

    std::vector<Town::Kind>    _animals;
    std::map<std::string, int> _animalWanted;   // by kind path: how many to send
    std::string                _animalResult;
    uint32_t                   _animalResultColour = kColourMuted;
    int                        _animalResultFrames = 0;

    std::vector<GoodsRow>      _goods;
    std::map<std::string, int> _wanted;   // by material path: how many to send
    std::string                _goodsResult;
    uint32_t                   _goodsResultColour = kColourMuted;
    int                        _goodsResultFrames = 0;

    std::vector<Town::Citizen> _people;
    std::map<const void*, std::string> _picked;   // key -> the name of the person picked there
    std::string                _peopleWhy;      // why the last click was refused
    std::string                _peopleResult;   // what the last send did
    uint32_t                   _peopleResultColour = kColourMuted;
    int                        _peopleResultFrames = 0;
    uint32_t                   _nameColour = 0;   // the resident cell's own text colour

    std::vector<std::pair<std::string, uint32_t>> _logShown;
    std::string _peer = "your neighbor";
    bool _sendOnFinish = false;
    bool _dragging = false;
    int  _dragOffsetX = 0;
    int  _dragOffsetY = 0;
};

void Open() {
    GameUpdateLoop* g = GameUpdateLoop::_singleton;
    if (g == nullptr || g->m_userInterface == nullptr || s_open != nullptr) return;
    const UI::Dialog* rsc = LoadPanel();
    if (rsc == nullptr) return;
    void* mem = System::MemoryAllocator::MemAlloc(sizeof(NeighbourWindow), 8);
    if (mem == nullptr) return;
    NeighbourWindow* window = ::new (mem) NeighbourWindow(g->m_userInterface, rsc);
    window->SetUpperLeft(s_x, s_y, false);   // PlaceOnce centres it the first time
    s_open = window;
    s_framesToRefresh = kRefreshFrames;
    Object::InternalPtr<UI::DialogInstance> ref(window);
    g->m_userInterface->AddDialog(&ref);   // dispatches OnOpened
}

}  // namespace

void PanelPollHotkey() {
    const ::Input::Device* dev = ::Input::Device::_singleton;
    ::Input::Configuration* cfg = ::Input::Configuration::_singleton;
    if (s_heldLatch) {   // HoldLatch's hold, one frame on
        ReleaseLatch(cfg);
    }
    if (dev == nullptr) return;
    const bool typing = cfg != nullptr && cfg->_keyMap != nullptr && cfg->_keyMap->_suspendCount > 0;
    if (!typing && dev->_keyboard[kKeyN].pressed) {
        if (s_open != nullptr) s_open->Close();
        else Open();
        return;
    }
    if (s_open != nullptr && --s_framesToRefresh <= 0) {
        s_framesToRefresh = kRefreshFrames;
        s_open->Refresh(false);
        s_open->Age();
    }
}

// The game is ending (or a new one starting): the game's UserInterface owns the window and goes
// with the game, so only forget it here (calling into a UI being torn down is not safe). The next
// game opens it centred again.
void PanelClose() {
    s_open = nullptr;
    s_placed = false;
    if (s_heldLatch) {
        ::Input::Configuration* cfg = ::Input::Configuration::_singleton;
        ReleaseLatch(cfg);
    }
}

}  // namespace Neighbour
