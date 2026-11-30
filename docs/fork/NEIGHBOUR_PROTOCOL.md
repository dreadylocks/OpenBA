# Neighbour towns: the wire protocol (version 2)

Every message the game (`src/ext/neighbour/`) and the relay (`tools/neighbour_server/src/index.js`)
exchange, defined once. Code comments point here instead of repeating the list.

It follows the interop spec being drafted in
[fran-cap/Banished-Interop-Spec](https://github.com/fran-cap/Banished-Interop-Spec) (issue #1, PRs #2
and #4): layer 0 (relay, envelope, seats), layer 1 (handshake), layer 2 (chat, presence) and layer 3b
(the separate-town profile). Where the spec is still open, this file says what we do today.

## Envelope

- A WebSocket (`wss://` to an internet relay, `ws://` to a test relay), one JSON object per **text**
  frame, at most 16 KB. Every object has a string `"t"`, its type; the other fields are flat (string,
  integer, boolean). Binary frames are not used: nothing here is bulk data.
- `GET /room/<name>` is a room; `GET /lobby` is the public list of lobby rooms; `GET /` a health line.
- Unknown types are ignored by both sides (a newer peer may send more). A receiver checks every field
  before using it; a bad message is dropped or answered with `error`, never trusted.
- There is **no default relay**: the game uses `neighbour.server` in `settings.cfg` or what the player
  types in the lobby's Relay box.

## Refuse or warn (layer 1, separate-town profile, settled in issue #1)

| Field | Different between the two towns | Where it is checked |
|---|---|---|
| `v` (protocol version) | **refuse** | relay, at `hello` / `create` |
| `dataHash` (retail data) | **refuse** (both non-empty and different) | relay, at `hello` |
| world hash (`hash`, the land the game built) | **refuse** the town that reports it second | relay, at `hash` |
| `simBuild`, `engine`, `engineVer` | warn (`compat`) | relay, at `hello`, to both towns |
| `mods` | warn (`compat`), naming what differs | relay, at `hello`, to both towns |
| `maxPlayers` | refuse when below the room's 2 seats | relay, at `hello` |

A refusal is an `error` with `"fatal": true`, and the relay closes the line; the game stops retrying
for that game and says why in the event log (or the lobby).

## Game -> relay

### `hello` (join a room; sent first on every connect)
| field | type | meaning |
|---|---|---|
| `v` | int | protocol version, 2 |
| `room` | string | the room name (also in the URL) |
| `pass` | string | the room password (the first town in sets it) |
| `name` | string | the town's display name (1..24 chars); never used to pick a seat |
| `token` | string, optional | the seat token from this town's first `welcome` (16..64 lowercase hex) |
| `lastSeq` | int | the last chat number this town has shown (newer lines are replayed) |
| `join` | bool, optional | true from the lobby's Join: refused if the room was not created in the lobby |
| `fresh` | bool, optional | true on a new game's hellos until its first `welcome` (never a loaded save, never a reconnect): the relay drops what this seat's earlier game left -- its buildings, roads, land and the resource changes still queued for the neighbour -- and tells an online neighbour (`unbuild`, `road` `off`, `released`) |
| `reload` | bool, optional | true on a loaded save's first hello: the same as `fresh` except that the resource changes queued for this town stay. The save may be older than what the seat holds, so the town then sends everything again: its buildings and claims on `welcome`, its road tiles (claims, and the finished ones as `road`) once the neighbour's land is in (`mirrorEnd`) |
| `engine` | string | `openba` |
| `engineVer` | string | OpenBA's version, e.g. `1.0.0` |
| `simBuild` | string | 16 hex: xxHash64 of version, git commit, compiler and target; `""` = unknown |
| `dataHash` | string | 16 hex: xxHash64 over WinData's `data0.pkg`, `data1.pkg`, `patch0.pkg`, `patch1.pkg` (each as name, size, xxHash64 of its bytes); `""` = unreadable |
| `mods` | string | the enabled mods in load order, `name|size|xxh64;...` (hash may be empty; `%`, `|`, `;` in a name as `%25`, `%7C`, `%3B`). Follows fran-cap's open proposal (name + size required, xxHash64 optional); only `handshake.cpp` and `decodeMods` in the relay spell it |
| `exts` | string | the active class B / C extensions, `id:formatVersion,...` |
| `maxPlayers` | int | the most towns this game takes in a room: 2 |

```json
{"t":"hello","v":2,"room":"river","pass":"secret","name":"Ashford","token":"ac24a0aa785d279c20581e821c702bf0",
 "lastSeq":12,"engine":"openba","engineVer":"1.0.0","simBuild":"5b1d0c3e9a77f210","dataHash":"8f2e44a1c09b3d6e",
 "mods":"BetterFields.pkm|48213|0c1f9e2d7a3b4c55","exts":"neighbour:5","maxPlayers":2}
```

### `create` (the lobby's Create room)
Every `hello` field except `room`, `token`, `lastSeq` and `join`, plus the new game's settings:
`seed` (int), `size` (int 0..2: 256 / 384 / 512), `disasters` (int 0/1), `start`, `terrain`,
`climate` (resource paths). Refused if the room exists. Then handled as the creator's `hello`.

The map type rides in `terrain`: a Continents room (a land each, sea between and all round,
`NEIGHBOUR_TOWNS.md` §12) sends `continents:` before the TerrainGenerator's path, e.g.
`continents:Game\Terrain\Valleys.rsc`; a one-land room sends the path alone. The relay stores and
hands it back as any path. A game that does not know a prefix cannot load the path and refuses to
join, so it never builds other land.

### `chat`
`text` (string, at most 200 chars after cleaning). Example: `{"t":"chat","text":"Hello from Ashford"}`

### `parcel` (goods, a family, livestock or seeds, delivered exactly once)
`id` (string `[0-9a-z_-]{1,40}`, unique per sender), `kind` (`goods` | `family` | `livestock` | `seeds`),
`body` (string, at most 8 KB): goods `Template\Path.rsc:resource:count,...` (up to 16 kinds); livestock the
same form, an animal template's path and how many (`Template\Sheep.rsc:6`; up to 16 kinds, each count
1..100000), the animals having left the sender's town; seeds `path,path` (1..64 crop or orchard templates,
each printable and at most 255 characters, no `,`), which the receiver adds to its agriculture list and the
sender keeps (NEIGHBOUR_TOWNS.md §18). A receiver whose game does not know an animal kind sends those
animals back in a livestock parcel of its own whose id is `r_` and the original's (cut to 40 characters); a
return is never sent back again. The relay refuses a livestock or seeds body the game could not read
(`bad parcel contents`); a relay older than 2026-11-29 refuses both kinds (`unknown parcel kind`, the
parcel stays in the sender's outbox), and a game older than that leaves them unacknowledged (the relay
keeps them). A family `age/gender/child;...`,
adults first: one household, its first two adults a married couple, each child theirs (a game sends one
family parcel per household, NEIGHBOUR_TOWNS.md §17). Optional on a family: `names` (string, at most
300 chars), one name per member in the body's order, `;` between them (`"Oskar;Greta;Lina"`, each at most
24 chars; an empty one leaves that member to the receiver's naming). Names are printable ASCII: a game
sends any other character as `?` (the game's own names are ASCII; a mod's may not be). A game that does not know the field
names the newcomers itself; the relay passes the field on, cleaned, and drops names that are not one per
member's worth (more than 12, or too long) without refusing the parcel. The sender resends a parcel on
every join until it gets `stored`.

### `agri`
`seeds` (string, `path,path` as a seeds parcel's body, or `""` for none): the crop and orchard kinds this
town has (its agriculture list), so the neighbour's window offers only the seeds it lacks. Sent on joining
while the neighbour is there, when it arrives, and when the list changes (checked every ~5 s). The relay
passes it to an online neighbour and keeps nothing (an older relay drops it; an older game ignores it, and
a game that has not heard one offers all its seeds). A bad list is answered `error` `bad agri`.

### `ack`
`id`: the receiver applied the parcel; the relay deletes it.

### `hash`
`hash` (hex, 1..32): the world (land) hash the town's map was built with. See the refuse table.

### Shared map (layer 3b)
| type | fields | meaning |
|---|---|---|
| `claim` | `id`, `rects` = `"x,y,w,h;..."` (at most 64 rects, 4096 tiles) | claim land; answered `claimed` |
| `release` | `rects` | give land back |
| `build` | `id` (`[0-9a-z_-]{1,40}`), `tmpl` (path), `x`, `y`, `z`, `rot`, `tx`, `ty`, `tw`, `th`, `built` (ints), `grp` (int 0..63), `bm` (`0`/`1` per footprint tile, row by row, optional), `dec` (`"x,y,w,h,rot,state"`, optional: the structure's ground decal over the footprint as its MapComponent holds it, its rotation and decal state), `wk` (one character per footprint tile, row by row, optional: `.` a tile it leaves, else the walkable terrain type it stamps there as a hex digit `0`..`b`; a bridge's or walkway's tiles over water, `mirror_look.h` `WalkList`) | a structure, its place and construction stage; the neighbour draws its model see-through and paints its ground (a stockpile's yard, a field's soil, a foundation); for `wk` it stamps the same walkable types and adds the structure's deck, so its citizens cross it too (a save keeps its own ground there). A relay older than 2026-11-29 drops `wk` |
| `unbuild` | `id` | it is gone |
| `road` | `cell`, `type`, `tt` (ints), `tmpl` (path); or `cell`, `off: true` | a finished road tile, or one taken up |
| `nat` | `op` (`rm` \| `add`), `cell` (int), `tmpl` (path) | a natural resource felled / mined out, or a sapling planted |
| `inv` | `gen` (int, a new one per list), `part` (int from 0), `last` (bool, on the final part), `dim` (int, on part 0: the map's side, so a road cell's tile can be read), and at most 12,000 characters of lists: `b` = `id:built;...` (every structure and the stage last sent), `r` = `cell:type;...` (every finished road tile on land the neighbour does not hold), `l` = `x,y,w,h;...` (its land: the structures' footprints and every road tile, finished or not, on land the neighbour does not hold) | the restate (`restate.h`): the town's whole list, 15 s after every `welcome` and once a minute after that (once its own queued changes have gone, at most 2 minutes late). The relay puts its record right from it: a structure the record holds and the list does not name is taken down (`unbuild` to the neighbour, its footprint `released` where the list does not name it), and so is a road tile, except one on the neighbour's land (the list cannot name those: a tile both towns laid a road on belongs to whoever won the land) or when `dim` is missing (`roadsOff`); free land the list names is claimed (`claims`); what the list names that the record lacks, or holds at another stage or road type, is asked for with `want`, except a building the relay refused for standing on the neighbour's land. A part out of turn drops the list; a list that matches writes nothing. A change sent down a line that died without closing is put right this way |

### `pause`
`on` (bool): this town paused (`true`) or carried on (`false`): the toolbar's pause / play or the pause
key. The relay passes it to the neighbour, whose game does the same (shared pause: either town pausing
pauses both). Sent again on arriving or joining while paused. Nothing is kept.

### `speed`
`x` (int 1..100): this town changed the game speed (the toolbar's speed buttons, or a disaster slowing the
game to 1x). The relay passes it to the neighbour, whose game takes the same speed. A town arriving is sent
the speed of the one already there. Nothing is kept.

### `walkers`
This town's villagers and livestock (in a pasture or roaming free), once a second while the neighbour is
online (`walkers.h`): `tmpl` (the citizen's or animal's template path) and `list` =
`id,x,y,z,yaw,clip,grp,scale,cloth;...`, integers: a small id per villager or animal while it lives, the
render position x 100, the yaw in degrees x 10, the animation clip it plays (0 standing, 1-4 walking,
others working), the mesh group (0 man, 1 woman), the size x 100 (100 adult, 83 student, 66 child) and the
model colour's fourth channel x 100 (a villager's clothes index; an animal's size). One message per
template, its list at most about 12,000 characters: a town of more than about 300 villagers sends its first
~300 (walkers.cpp kMaxListChars), and at most 200 animals. The relay passes it on and keeps nothing; the
neighbour draws each one see-through and lets one no message names for 4 s go. Builds before
2026-11-27 sent the fourth channel as a whole number: a game of either age draws the other's villagers in
the wrong clothes (the relay's compat warning names the other build).

### `piles`
A stockpile's piles (`mirror_look.h`): `id` (the structure's), `goods` = the templates of the goods it
stores, `|` between them, and `list` = one entry a footprint tile, in row order, comma-separated: empty for
a tile with nothing on it, else `good.mesh`, the good's index in `goods` and the mesh of that good's pile
model (its ModelDescription's group 1) the tile shows. The two lists together are at most 12,000
characters. Sent when a stockpile's piles change (checked every 5 s), and all of them every minute and
when the neighbour arrives. The relay passes it on and keeps nothing; the neighbour draws the piles on its
mirror of the stockpile, and keeps them for a mirror that has not arrived yet.

### `ping`
Every 25 s, whatever else the town is sending; answered `pong` at once (without waking the room). A game
that hears nothing on its line for 60 s takes it as dead (it died without closing: writes still go, and the
OS takes minutes to notice), closes it and connects again (`link.h` `deadMs`), so the join's replay and the
restate put right what went down it.

## Relay -> game

| type | fields | meaning |
|---|---|---|
| `welcome` | `seat` (0/1), `peer` (name or `""`), `online` (bool), `created` (bool), `token` (only on a first join: keep it), and for a lobby room `seed`, `creator`, `size`, `disasters`, `start`, `terrain`, `climate` | joined |
| `peer` | `name`, `online` | the neighbour arrived or left |
| `chat` | `from`, `text`, `seq` | a line (also replayed on join: the newest 20 after `lastSeq`) |
| `parcel` | `id`, `kind`, `body`, `from`, and a family's `names` when it has them | a parcel for this town |
| `agri` | `seeds` | the neighbour's crop and orchard kinds, as above |
| `stored` | `id` | the relay holds this town's parcel |
| `hashCheck` | `same` (bool), `mine`, `theirs` | the two towns' land compared |
| `compat` | `warn` (a sentence for the event log) | a difference that only warns (another build, other mods) |
| `pause` | `on`, `from` | the neighbour paused (`true`) or carried on (`false`): do the same |
| `speed` | `x`, `from` | the neighbour changed the game speed: take the same |
| `walkers` | `tmpl`, `list` | the neighbour's villagers and livestock, as above |
| `piles` | `id`, `goods`, `list` | the piles on one of the neighbour's stockpiles, as above |
| `claimed` | `id`, `ok` (bool), `why` | the answer to a `claim` |
| `claims` / `released` | `seat`, `rects` | the neighbour claimed / released land |
| `claimBlock` | `bx`, `by`, `size`, `owner` (one char per tile: the neighbour's seat digit or `.`) | the neighbour's land, on join |
| `build` / `unbuild` / `road` / `nat` | as above | the neighbour's; on join: every building, then `mirrorEnd` `count`, every road (`roadBatch`), the roads taken up while this town was away (`roadsOff`), then `roadsEnd` `count`, the queued `nat`s. A game drops the mirrors the list did not name at `mirrorEnd`, and at `roadsEnd` (when `count` road tiles arrived) takes up the neighbour's roads it holds that the list did not name: both were taken down while its line was down |
| `want` | `b` = ids, or `r` = cells, comma-separated (at most 12,000 characters a message) | the answer to an `inv`: the record lacks these of the town's, or holds them at another stage or road type; the town sends their `build` / `road` again |
| `error` | `why`, `fatal` (bool, optional) | a problem; `fatal` = refused, the line closes, do not retry |
| `pong` | | |

Example of a refusal: `{"t":"error","why":"your Banished game data is not the same as Ashford's, ...","fatal":true}`

## Seats (layer 0)

A room has two seats. A town's first `hello` (no `token`) takes a free seat, and its `welcome` carries
a random 128-bit `token`; the room keeps only a SHA-256 of it. Every later `hello` sends the token back
and gets the same seat, whatever its `name`. A town with no token, or one the room does not know, takes
a free seat or is refused (`already has two towns`). A room made before tokens existed knows its towns
by name only; each such seat is handed its token once, to the town with that name. The game keeps its
token in its save (neighbour save payload v4 and later, `protocol.h` `SavedState`) and, the moment it arrives,
in `<Documents>/Banished/neighbour_seats.txt` beside `settings.cfg` (one line per relay, room and town;
`seat_store.h`), so a town that quits or crashes before saving keeps its seat. A hello with no token in
the save, and the lobby's Join, send the one from that file. The file never leaves the machine.

## Lobby (`/lobby`)

`{"t":"list"}` -> one `room` per lobby room (`name`, `creator`, `seats`, `size`, `disasters`, `start`,
`terrain`, `climate`, `lastActive`; never a password or seed), then `roomsEnd` `count`.

## Not yet (agreed in issue #1, planned after this version works between two machines)

- A **harvest lease**: a town asks the relay before felling a tree, so two towns cannot fell the same one.
- A periodic **repair snapshot**: now done in two parts. Buildings, roads and land: the restate (`inv` /
  `want`, `roadsEnd`, the 60 s dead-line check). Natural resources: the nature sync (`natSyncReq` and the
  rest, `nature_sync.h`). Both go through the relay rather than straight between the two games.
- The reference relay the working group proposes (`unbanished-server`, a self-hostable native server) is
  not used yet; its spec is not written. The Worker relay stays.
