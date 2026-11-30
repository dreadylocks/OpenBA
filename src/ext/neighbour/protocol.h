#pragma once
// ============================================================================
// src/ext/neighbour/protocol.h -- NOT RETAIL. ext.neighbour (class C): the wire messages
// ============================================================================
// docs/fork/NEIGHBOUR_TOWNS.md §3. The game and the relay (tools/neighbour_server/) swap
// small JSON objects, one per WebSocket text frame. Every object has a string "t" (its
// type); the rest are flat fields: strings, integers, booleans. Nested values from a newer
// server are skipped, never trusted. EVERY MESSAGE, with its fields and types, is listed once in
// docs/fork/NEIGHBOUR_PROTOCOL.md; the layer-1 hello fields are handshake.h's.
//
// Everything here is standard C++ with no game or socket code: tests/unit/ext_neighbour_test.cpp
// links it alone. EVERY incoming byte is untrusted (a bad message must never crash a town):
// Parse bounds every length and fails closed.
// ============================================================================

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace Neighbour {

constexpr int      kProtocolVersion = 2;   // 2: the layer-1 hello (handshake.h) and seat tokens
constexpr size_t   kMaxMessageBytes = 16 * 1024;  // a frame larger than this is dropped
constexpr size_t   kMaxChatChars    = 200;        // after Sanitize
constexpr size_t   kMaxNameChars    = 24;

// One flat JSON object. Field order is kept (the encoder writes it as given).
class Message {
public:
    std::string type;   // "t"

    Message() = default;
    explicit Message(std::string t) : type(std::move(t)) {}

    Message& Set(const std::string& key, const std::string& value);
    Message& SetInt(const std::string& key, int64_t value);
    Message& SetBool(const std::string& key, bool value);

    // False (and `out` untouched) when the field is absent or of another kind.
    bool Get(const std::string& key, std::string& out) const;
    bool GetInt(const std::string& key, int64_t& out) const;
    bool GetBool(const std::string& key, bool& out) const;
    std::string GetOr(const std::string& key, const std::string& fallback) const;

    std::string Encode() const;

private:
    enum class Kind : uint8_t { String, Int, Bool };
    struct Field {
        std::string key;
        Kind        kind;
        std::string s;
        int64_t     i = 0;
    };
    std::vector<Field> fields_;
    Field*       Find(const std::string& key);
    const Field* Find(const std::string& key) const;
    friend bool Parse(const std::string& text, Message& out);
};

// Parse one object. False on anything malformed, oversized, or without a string "t".
bool Parse(const std::string& text, Message& out);

// Text for the game's UI: UTF-8 and control characters become '?' or are dropped (the
// game's fonts are not known to cover more than printable ASCII), whitespace runs
// collapse to one space, ends are trimmed, and the result is cut to `maxChars`.
std::string Sanitize(const std::string& text, size_t maxChars);

// The address the game connects to: `server` (any trailing '/' dropped) + "/room/" + the room
// name, percent-encoded. The relay keeps one Durable Object per room name.
std::string RoomUrl(const std::string& server, const std::string& room);

// A parcel's contents on the wire. Goods: "path:count,path:count" (a path has no ',' and its
// count is the text after the LAST ':'; 1..kMaxParcelCount each, at most kMaxParcelLines lines).
// A family: "age/gender/child;..." (age in the game's own unit, CitizenComponent +0x3C: on the stock
// data adult at 2.0, lifespan at least 12; gender 0|1, child 0|1; 1..kMaxFamily members). The receiver keeps
// an arriving age below its shortest lifespan (town.cpp ArrivalAge).
constexpr int kMaxParcelCount = 100000;
constexpr int kMaxParcelLines = 16;
constexpr int kMaxFamily      = 12;
struct FamilyMember {
    float   age = 0.0f;
    int32_t gender = 0;
    bool    child = false;
};
std::string EncodeGoods(const std::vector<std::pair<std::string, int>>& goods);
bool DecodeGoods(const std::string& text, std::vector<std::pair<std::string, int>>& out);
std::string EncodeMembers(const std::vector<FamilyMember>& members);
bool DecodeMembers(const std::string& text, std::vector<FamilyMember>& out);
// A family's names: the parcel's optional "names" field, "Anna;Tom;Mia", one per member in the body's
// order. Optional on purpose: an older build ignores the field and names the newcomers itself, and a
// relay that does not know the field drops it (the family still arrives). Each name is Sanitize'd to
// kMaxCitizenNameChars with ';' removed; an empty one keeps its place (the receiver names that one).
// Decode refuses (and the receiver then ignores the names) unless there is exactly one per member.
constexpr size_t kMaxCitizenNameChars = 24;
std::string CleanCitizenName(const std::string& name);
std::string EncodeNames(const std::vector<std::string>& names);
bool DecodeNames(const std::string& text, size_t members, std::vector<std::string>& out);

// Tile rectangles on the wire (land claims, M2): "x,y,w,h;x,y,w,h" (whole tiles, w and h >= 1,
// inside a kMaxMapDim square, at most kMaxRects rectangles).
struct TileRect { int x = 0, y = 0, w = 0, h = 0; };
constexpr int kMaxMapDim = 1024;
constexpr int kMaxRects  = 64;
constexpr int64_t kMaxClaimTiles = 4096;   // tiles in one claim / release message (the relay's kMaxClaimTiles)
std::string EncodeRects(const std::vector<TileRect>& rects);
bool DecodeRects(const std::string& text, std::vector<TileRect>& out);

// Crop, orchard-tree and livestock kinds by their template path (the town's agriculture list,
// CitizenBehavior +0x120): "path,path" (a path has no ',', is printable text of at most 255
// characters; 1..kMaxKinds of them). A seeds parcel's body, and the `agri` message's list (which may
// be empty: a town with no seeds yet).
constexpr int kMaxKinds = 64;
std::string EncodeKinds(const std::vector<std::string>& paths);
bool DecodeKinds(const std::string& text, std::vector<std::string>& out);   // false on "" too

// The parcel kinds (Parcel::kind). `goods` and `family` since M1; `livestock` and `seeds` since
// 2026-11-29 (NEIGHBOUR_TOWNS.md §18): an older relay refuses those two kinds (the parcel stays in
// the sender's outbox and is offered again on every join) and an older game leaves them
// unacknowledged (the relay keeps them for it). Nothing is ever lost to an older peer.
//   goods      EncodeGoods: materials, out of storage here and into storage there
//   family     EncodeMembers (+ names): one household, moving
//   livestock  EncodeGoods: animal templates and how many; they leave here and arrive there when a
//              pasture of that kind has room
//   seeds      EncodeKinds: crop and orchard kinds; the receiver gets each one, the sender keeps it
constexpr const char* kKindGoods     = "goods";
constexpr const char* kKindFamily    = "family";
constexpr const char* kKindLivestock = "livestock";
constexpr const char* kKindSeeds     = "seeds";
bool ValidParcelKind(const std::string& kind);
// Animals a town cannot keep (its game does not know the kind) go back to their sender in a livestock
// parcel of their own, its id the original's with "r_" before it (cut to kMaxParcelIdChars). A game
// never makes an id with '_' (neighbour.cpp NewParcelId), so the prefix marks a return; a return that
// cannot be kept either is not sent back again.
std::string ReturnedParcelId(const std::string& id);
bool IsReturnedParcel(const std::string& id);

// A parcel: goods, a family, livestock or seeds, with an id unique to its sender (the relay and the
// receiver use it to never deliver one twice). `body` is EncodeGoods / EncodeMembers / EncodeKinds text.
struct Parcel {
    std::string id;     // 1..kMaxParcelIdChars of [0-9a-z_-]
    std::string kind;   // ValidParcelKind
    std::string body;
    std::string from;   // the sending town's name (received parcels)
    // A family's names (EncodeNames text, or empty). NOT in the save payload, so that a save keeps
    // loading in older builds: a family parcel restored from a save travels without its names, and its
    // people arrive with names the receiving game gives them.
    std::string names;
};
constexpr size_t kMaxParcelIdChars = 40;
bool ValidParcelId(const std::string& id);
// A seat token: what the relay hands a town on its first join (welcome "token") and the town sends
// back in every later hello. 16..64 characters of [0-9a-f]; empty = none yet.
constexpr size_t kMaxTokenChars = 64;
bool ValidToken(const std::string& token);

// The class C save payload (save_state.h, the save tail's codec): what a town remembers about its
// room between sessions.
//   v1: the room name and the last chat sequence number seen (the relay replays anything newer).
//   v2: + the OUTBOX (parcels this town sent that the relay has not yet confirmed it holds; they
//       are sent again on the next connect), the RECEIVED ids (the last kKeepReceivedIds parcels
//       applied here; a repeat is acknowledged and dropped) and the WAITING parcels (goods that
//       did not fit in storage yet; delivered as room appears).
//   v3: + how to get back in: the town's name, the room password and the relay address (a game
//       started from the Multiplayer lobby has no settings.cfg keys), and the world hash its map
//       was built with (empty when unknown).
//   v4: + the seat token the relay gave this town on its first join (empty before that). A hello
//       carries it; the relay seats the town by it, never by its name.
// The outbox and the waiting list hold parcels of every kind (ValidParcelKind); livestock and seeds
// parcels need no new format (still v5), so every other save still loads in older builds. A build
// older than 2026-11-29 knows only goods and family: it refuses to load a save that holds a livestock
// or seeds parcel not yet sent or still waiting ("ext:neighbour state is damaged").
struct SavedState {
    std::string              room;
    int64_t                  lastSeq = 0;
    std::vector<Parcel>      outbox;
    std::vector<std::string> received;
    std::vector<Parcel>      waiting;
    std::string              town, pass, server, worldHash;
    std::string              token;
    // v5: the shared map's changes still waiting for the relay (shared_map.h SaveWaiting), so a town
    // that quits while offline sends them on its next connect.
    std::vector<std::string> mapWaiting;    // road / nat messages, each its JSON text
    std::vector<std::string> mapUnbuilds;   // ids of structures that are gone
    std::vector<TileRect>    mapClaims;     // land to claim (road tiles; structures are claimed again anyway)
    std::vector<TileRect>    mapReleases;   // land to give back
};
constexpr int32_t kPayloadFormat     = 5;   // the registry row's formatVersion
constexpr size_t  kKeepReceivedIds   = 128;
constexpr size_t  kMaxSavedParcels   = 64;      // per list
constexpr size_t  kMaxSavedWaiting   = 20000;   // the newest; shared_map.cpp kMaxPending
constexpr size_t  kMaxWaitingBytes   = 1024;    // one waiting message
constexpr size_t  kMaxSavedUnbuilds  = 4096;
constexpr size_t  kMaxSavedRects     = 65536;   // per list
std::vector<uint8_t> EncodeState(const SavedState& s);
bool DecodeState(int32_t formatVersion, const std::vector<uint8_t>& bytes, SavedState& out);

}  // namespace Neighbour
