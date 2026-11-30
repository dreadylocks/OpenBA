# Neighbour towns: the fork's plan

This fork (`dreadylocks/OpenBA`, a just-for-fun fork of `fran-cap/OpenBA`) adds a two-player
"neighbour towns" mode: each player runs their own town on one shared map, and the towns trade,
swap migrants and send messages through a small relay server the user hosts. An optional
`island_maps` generator comes later.

Ground rules (from the user, 2026-10-19):
- Everything new is an **extension in `src/ext`** per `docs/extensions/DESIGN.md`: class B/C,
  off by default, so plain single-player stays faithful and the faithful gates still apply.
- If a repo rule (CLAUDE.md, DESIGN.md, DIRECTION.md) blocks a fork goal, **ask the user**;
  don't work around it silently. Known clashes are in §5.
- Explain things to the user in plain words (simple analogies), not jargon.
- Never push or add remotes without asking.

Status (2026-10-24): M0 to M3 done, except a colour tint on the neighbour's buildings; a lobby room can
be a Continents map, a land each with sea between and all round (§12). A
Multiplayer lobby on the main menu creates and joins rooms; both towns build the same map with the
same forests; the neighbour's land is claimed, their buildings are drawn in your game and are solid,
their roads are real roads, and a tree felled or planted in one town is felled or planted in the
other. In game, N opens the Neighbor window: goods, the townspeople to pick from, chat (§17), livestock and seeds (§18). On 2026-10-23 the branch took in
upstream (the native macOS port among it), moved its save state onto upstream's save tail v2, and
speaks protocol 2: seats by token, the layer-1 handshake, no built-in relay, a WebSocket client on the
Mac (§11). What was built and how it was tested: §7 (M0), §8 (M1), §9 (M2), §10 (M2 leftovers and
M3), §11 (protocol 2, the Mac). Every message: `NEIGHBOUR_PROTOCOL.md`. Playing the Mac against the
PC: `MAC_VS_PC.md`. Next steps: §6.

---------------------------------------------------------------------------------------------

## Decisions so far (2026-10-19)

- **Split world** (option B in §2) for neighbour towns: each PC still simulates only its own town.
- **Full mixing, no border** (the user, 2026-10-19, superseding the border line): both towns build
  anywhere on one shared map. Land is claimed through the server (first come, first served),
  resources are shared (a tree felled in one town is gone in the other), the neighbour's roads
  are real roads in your copy, the neighbour's buildings block your citizens' paths, and the
  neighbour's buildings and roads draw with a colour tint. Design: "Mixed world design" in §2.
  The border line is no longer an intermediate step.
- **No islands needed for it.** `island_maps` is a separate, optional feature for later.
- **Machines**: the user's Windows PC (their normal Banished PC) is where the game is built,
  tested and played; development moves there (clone of this fork, Claude Code on the PC). The
  user's Apple Silicon Mac can cross-build the Windows exe (`tools/build.sh build --cross`) and,
  since upstream's Metal port (merged 2026-10-23), builds and runs the game natively too
  (`tools/macos/make_app.sh`). Next goal: the Mac against the PC (`MAC_VS_PC.md`).
- **Upstream** (2026-10-23, the user): merged into `neighbour-towns` (merge commit `e52d19590`), not
  rebased, so commit `69fc77c` (linked from the interop spec's comparison) stays valid.
- **Interop spec** (fran-cap/Banished-Interop-Spec): the user is the one maintainer implementing layer
  3b, the separate-town profile. Shared-town co-op is not part of this branch's work.
- **Server: Cloudflare Workers + Durable Objects** (the user, 2026-10-19), not a Python relay
  behind Tailscale: always on, free tier, TLS included, no port on anyone's PC. See §3.
- **Fork**: `dreadylocks/OpenBA`, public (also covers the GPL when the exe is shared with the
  friend). Work branch: `neighbour-towns`.

---------------------------------------------------------------------------------------------

## 1. Island maps (later, optional)

(What was built instead, for lobby rooms: the Continents map, §12. This section is the background.)

### How a Banished map is made

Think of a pie dish. The generator makes a terrain **twice as wide as the playable map**
(`src/game/Game/worldgen.cpp:198`, `gridSize = 2 * mapSize`; heightmap index `x + gridSize/2`,
`mapquery.cpp:62-66`). The playable square sits in the middle; the ring around it is scenery
that is drawn (`geometry_draw.cpp:180-230`) but not used.

1. **Base shape = a bowl** (`wg_BaseHeightmap_e5d0` -> `WgCells_BaseHeightmap`,
   `src/game/Game/worldgen_cells.cpp:38-66`). Each point blends gentle "valley" noise
   (`base = (pn1+1)*8`) with rough "mountain" noise (`h = (pn2+0.25)*48 + pn1`, **clamped to at
   least 2.0**). The weight `w = 1/(1.1^((dim*0.25+16) - dist) + 1)` is about 0 inside a circle of
   radius `mapSize/2 + 16` and about 1 outside it. The tile classifier (`maptilegrid.cpp:47-57`):
   height < -1.4 deep water, < -0.25 shore water, -0.25..0.75 and flat buildable, else mountain.
   **So everything outside that circle is >= 2.0 and can never be water.** The playable square's
   corners reach into the mountain ring; its edge midpoints are mostly valley.
2. **One main river, edge to edge** (`wg_f390_coastline`, `worldgen_f390_coastline.cpp:615`).
   Despite its name ("coastline ring") it is an open wiggly line from one side of the big
   terrain, through the middle, out another side; retried until one fits.
3. **Side valleys** (`wg_f390_paths`, `worldgen_f390_ranges.cpp:571`) branch off it to the border.
4. **Lake pits** (`wg_f390_ranges`, misnamed "mountain ranges", `worldgen_f390_ranges.cpp:491`)
   and river points (`wg_f390_rivers`) inside the map.
5. **Carving** (`wg_f390_stamp`, `wg_f390_carve`) presses land down along all of those; then
   erosion and two smoothing passes.

"Land at the edges" is rule 1 (the radial blend plus the clamp). Nothing else forces it.

**Why it exists** (best reading): it hides the end of the world behind natural-looking
mountains; it puts the good land in the middle, where the start-town search begins
(`starttown.cpp:366`, a spiral from the map centre); it gives the river and valleys somewhere to
come from, which is how traders and nomads arrive.

### What depends on it

| Thing | Depends? | Detail |
|---|---|---|
| Nomads | **Yes** | `ImmigrationComponent::Spawn` (`Component/immigrationcomponent_states.cpp:275-383`) picks a random side, `_spawnEdgeDistance` (10) tiles in, and needs walkable land in the **same zone as the Town Hall** (`FindSpawnCell`, :201-234). None found: `return`, and the hall retries every frame forever, silently. |
| Trader boats | **Yes** | Route = polyline 0, the main river (`Component/boatcomponent_route.cpp:312-466`): approach lane, A* through water types 7/8/9 (buffer 0x1000 cells) to the dock and back. `poly->size` on record 0 is unguarded (:349). Unreachable dock: the boat sails past and the trader is silently lost. |
| Camera | No | Clamps only its focus point to the playable square (`Game/camera_input.cpp:225-235`). |
| Water drawing | **Backwards** | There is no sea plane. Water is drawn only as strips along the path centrelines and as shore patches around `waterFeatures` (`Game/water_contour_mesh.cpp`, phases 1/2). Lowered edges would be a dry seabed. |
| Zones | Yes | `FillZones` (`Action/action_pf_roots_road.cpp:56-93`) floods walkable land; water splits zones; `Map::RequestPath` rejects cross-zone paths. |

Nothing else enters from the edge (livestock appear at the trading post, wild animals live
inside, no citizen ever emigrates). River sounds sit on the river line (`starttown.cpp:4935-4960`).

### Proposal: `island_maps` (class B)

Class B, not C: the save already stores the finished terrain and water mesh
(`geometry_serialize.cpp`), so an island save needs no new data.
1. New base shape: land in the middle, below -1.4 past a noise-wobbled coastline, sea to the rim.
2. Path 0 becomes a sea lane: a closed ring in deep water a few tiles off the shore, so the
   trader route code works unchanged with short A* legs.
3. Draw the sea: try (a) one huge `waterFeatures` entry so the phase-2 mesher covers every
   underwater cell; else (b) a flat sea quad with the existing water material.
4. Nomads land on the beach: walk inward from a random sea edge point to the first walkable
   cell in the Town Hall's zone. Later: a boat drops them off.
5. An "Islands" choice in the new-game menu while the extension is on.

---------------------------------------------------------------------------------------------

## 2. Neighbour towns

### Facts that decide the design
- **There is no Player object.** Everything hangs off `GameUpdateLoop::_singleton`
  (`Game/GameUpdateLoop.h:116`); "the town" is one town manager (`CitizenBehavior`,
  `m_citizenList`): citizens, houses (`field_0x20`), storage tally (re-counted every tick,
  `Entity/citizenbehavior.cpp:640`), trade credit (`field_0x1AC`). One sim = one town.
- **Same seed = same map, on the same build.** `[WorldHash]` (`gameupdateloop_load.cpp:1235`,
  `worldgen.cpp:400`) was 9/9 identical (LOADPLAN.md:13). Inputs: seed, map size row (0/1/2 =
  256/384/512), the TerrainGenerator and MapGenerator (start condition) resources, the exe and the
  B/C extension set. Some worldgen maths uses the platform libm (`worldgen_f390_erosion.cpp:84`,
  `starttown.cpp:381`), so both players must run the same exe; compare the hash on join.
  The seed comes from `NewGameDialog::GenerateRandomSeed` (`Dialog/newgamedialog.cpp:204`).
- **The sim after that is not repeatable** (`newgamedialog.cpp:216-230`), and there is no command
  queue: tools and ~70 dialogs change game objects directly.

### Options
- **A. Lockstep** (both PCs run the whole map and swap only clicks): needs a fully repeatable
  sim, two towns in one sim (a second town manager touches storage, census, jobs, the work
  scheduler, every dialog), every click queued, desync detection. Months, fragile. Rejected.
- **C. Host runs both towns, friend streams a view**: still two towns in one sim, plus streaming
  thousands of entities; laggy for the friend. Rejected.
- **B. Split world (chosen)**: each PC runs an ordinary single-player game containing **only
  its own town**; the server is the postman.

### Mixed world design (chosen 2026-10-19: full mixing)
Each PC still runs only its own town; what is shared is the LAND. Your copy holds your real
town plus a mirror of the neighbour's buildings, roads and resource changes.
- **Map**: same seed and settings from the server; the joining client checks the world hash.
- **Land claims (the server is the referee)**: placing a building, road, bridge or fence first
  marks its tiles "pending" locally and sends a claim; the room's Durable Object (one request at
  a time, so it can never grant the same tile twice) answers granted / refused and tells the
  other town. Refused: the plan is cancelled and its materials refunded. Your game rejects
  placement on tiles the neighbour holds, in the same checks a border would have used
  (`Map::TestPlacement`, `Player/tool_base_path.cpp:101`, the road tool `roadtool.cpp:~150`,
  bridge and fence tools; the on-map check is `tool_base_ray.cpp:357`). Claims persist in the
  Durable Object, so they hold while a player is offline. **Open**: building while offline
  (proposal: only on tiles you already hold).
- **Shared resources**: trees, stone, iron, and later fish and game. **Prerequisite**: both copies
  must start with the SAME scatter, but the tree/stone scatter draws from the gameplay RNG after
  the founding spawns (`starttown.cpp:4619, 4640-4652`), so today it differs between screens.
  Fix: one town generates the scatter and the other receives it (or the scatter gets its own
  seeded RNG, behind the extension). After that, every change is an event (tree felled / planted /
  grown, deposit mined out); a resource removed by the neighbour must leave your copy through the
  game's own removal path so a citizen mid-job cancels cleanly. Two towns taking the same tree at
  once: a resource claim through the server, or accept a rare double harvest (open).
- **Neighbour roads are real**: in your copy they are actual road tiles (speed bonus, pathing),
  owned by the neighbour (you cannot remove them). **Unknown**: how roads are stored (tile flags
  or entities) and whether a road can exist without your town manager owning it.
- **Neighbour buildings block paths**: their footprints are written into your map's occupancy /
  pathing so your citizens walk around them and zones (`FillZones`,
  `Action/action_pf_roots_road.cpp:56-93`) stay correct. They are still NOT your entities: your
  town manager must not count their houses, storage or jobs. This is the main unknown (it was
  already, for look-only ghosts, and now the ghosts must also be solid). Fields, orchards and
  pastures the same way.
- **Tint**: the neighbour's buildings and roads draw with a colour tint (one colour per player),
  a per-instance colour multiplier in our own DX11 renderer (`src/render/dx11/`, our code, so no
  retail shader content). Models come from the user's own install at run time.
- **Start towns**: two start spots, far enough apart, found by the start spiral
  (`StartTown_FindSpawnTile`, `starttown.cpp:368`) from two different points; the second town's
  founding land is claimed like any other.
- **Not shared** (each copy is separate): citizens, livestock, fire, disease, weather events.
- **Trade**: you pack goods into an export at your Trading Post (removed from storage at once,
  so nothing is duplicated). The neighbour's post gets a merchant boat carrying exactly those
  goods (write its `manifest` / `tradeId` directly, `Component/tradecomponent_dock.cpp:245`) and
  barters with it in the normal Trade window (`Dialog/tradeui*.cpp`). Payment sails back;
  unsold goods come home.
- **Migrants**: "send a family" from the Town Hall: they walk to the map edge and leave. They
  arrive next door as an ordinary nomad group spawned at the map edge, accepted or
  refused in the usual window (`ImmigrationComponent`, Accept :459, `NomadComponent::ConvertToCitizen`
  :406). Adding citizens directly: `Game_SpawnCitizens_Impl` (`Dialog/debugui.cpp:409`).
- **Messages**: a chat line and neighbour news in the event log.
- **Mirror updates**: claims, placements, build progress, demolitions and resource changes are
  sent as events when they happen, plus a full snapshot {template name, position, rotation,
  built %} every ~10 s to repair anything missed. The instant-build path for real buildings is
  the `placeStructure` lambda (`starttown.cpp:1425-1790`).
- **Time**: each town keeps its own clock and speed; optional "speed lock" (both at the slower
  player's speed, pause pauses both).
- **Saves**: still single-player saves, plus a class C record in the save tail (upstream's save tail
  v2, spec PR #2): `src/ext/neighbour/save_state.{h,cpp}` is ext.neighbour's `StateCodec`, registered
  in `src/ext/state_codecs.cpp` beside restricted_foods'. The payload is `protocol.h` `SavedState`
  (v4: room, how to get back in, the seat token, parcels in flight). A payload that cannot be read
  refuses the save, as the spec's reader rules say. (Until 2026-10-23 this was the fork's own
  `SaveTail::RegisterPayload`, commit `e962d2aa1`; gone with the merge.)
- **Hooks**: per frame `Neighbour::BeginFrame()` in `GameUpdateLoop::Update` beside
  PerfX/WalkBatch (`gameupdateloop.cpp:576`); per-game setup next to `Ext::LockForGame` /
  `SelectForGame` (`gameupdateloop_load.cpp:735, 739`). The network runs on its own thread; the
  game only drains a queue, so a slow network never stalls the sim.

### Milestones
- **M0 Plumbing** (DONE 2026-10-19, §7): game built and running on the PC; relay server up; the
  game connects, joins a room, shows a chat line in the event log; class C payload plumbing.
- **M1 Letters** (DONE 2026-10-19, §8; works on two separate maps): goods parcels, families,
  chat from the game (the Neighbour panel).
- **M2 Shared map** (DONE 2026-10-20, §9, §10): the Multiplayer lobby, seed and settings from the
  room, hash check, two start towns, land claims (fences and bridges too), the neighbour's buildings
  mirrored with their construction stage and solid for walking. Open: a real colour tint.
- **M3 Shared roads and resources** (DONE 2026-10-20, §10): real neighbour roads; the same resource
  scatter on both screens; resource change events (felled, mined out, planted).
- **M4 Extras**: speed lock, visible boats/walkers carrying parcels and migrants.

---------------------------------------------------------------------------------------------

## 3. The relay server

Chosen 2026-10-19: **Cloudflare Workers + Durable Objects** (free plan; check its current
limits before relying on them). The earlier plan (plain TCP to a Python asyncio relay behind
Tailscale) is the fallback.
- **Transport**: WebSocket over TLS (`wss://`), because Workers accept HTTP/WebSocket only, not
  raw TCP. One network thread in `src/ext/neighbour/`, behind a small `src/platform` seam: on
  Windows the OS's own WinHTTP WebSocket client (`WinHttpWebSocketCompleteUpgrade`, Windows 8+), on
  macOS the OS's Network.framework (`src/platform/darwin/websocket_darwin.cpp`), so still no
  third-party library; the Linux build has a stub.
  Keep the message format separate from the transport, so the Tailscale/TCP fallback is a swap.
- **Server**: a small Worker (plain JavaScript, `tools/neighbour_server/src/index.js`) plus one Durable Object per room. A room = two seats
  + a shared password; forwards messages; **keeps parcels for an offline player** in the
  object's storage; remembers each town's last snapshot. Lives in `tools/neighbour_server/`.
- **No built-in relay** (2026-10-23, interop spec layer 0): the game used to default to the user's own
  Worker; now the relay is `neighbour.server` in `settings.cfg` or the lobby's Relay box. Whoever plays
  deploys a relay (or runs one locally) and both towns point at it. The working group's proposed
  reference relay (`unbanished-server`) is not used yet: its spec is not written.
- **Messages and rules**: `NEIGHBOUR_PROTOCOL.md` (protocol 2), defined once.
- **Safety**: TLS from Cloudflare + the room password. The game validates every incoming
  message (sizes, counts, names, positions): bad data must never crash a town.
- **Later, if walkers are streamed**: ENet (MIT, ~6 C files in `third_party/`).
  GameNetworkingSockets (BSD) is licence-clean but overkill (protobuf + OpenSSL under MinGW).
- A "fake neighbour" script that plays the other town lets one person test trade and migrants.

---------------------------------------------------------------------------------------------

## 4. Development setup

**PC (primary).** Windows, the user's Banished 1.0.7 install (default `C:/GOG Games/Banished`;
set `BANISHED_DIR` if elsewhere). One-time:
1. Git for Windows, Python 3, `pip install cmake ninja`.
2. MSYS2, then `pacman -S mingw-w64-ucrt-x86_64-gcc` in a fresh install (CLAUDE.md's "don't
   `pacman -S`" is about the original developer's stale install). Put `C:\msys64\ucrt64\bin` on
   PATH. Expect a newer GCC than the reference 13.1.
3. Claude Code for Windows.
4. `git clone -b neighbour-towns https://github.com/dreadylocks/OpenBA.git`, then
   `git submodule update --init`, then `tools/build.sh run` (builds, deploys, starts a new game).
5. The exe needs `FrancophilSans.ttf` and `FrancophilSans-Bold.ttf` beside it or installed: they
   ship in the upstream `OpenBA-v1.0.0.zip` release, never in the tree.

State on the PC (2026-10-19): Banished from Steam at
`C:/Program Files (x86)/Steam/steamapps/common/Banished` (`BANISHED_DIR`); Python 3.13 (python.org,
`python` only, no `python3`), pip cmake 4.4.4 + ninja 1.13.2, MSYS2 UCRT64 GCC 16.2.0 first on the
user PATH. Debug build: 0 errors, 156 warnings; `tools/build.sh unit` 1174 tests, 0 failures,
5 skipped (ToolKit, fonts); the gate passes after `4c9b37a99` (boot load ~25 s before frame 1
there, which the old 20 s watchdog budget killed). The upstream v1.0.0 exe also starts a new game.

**Mac.** Two builds, both from the same checkout:
- **Native** (upstream's Metal port, `docs/macos/README_MAC.md`): full Xcode with its Metal toolchain
  (`xcodebuild -downloadComponent MetalToolchain`, ~690 MB), `brew install cmake ninja meson`, the SDL
  and FreeType submodules, then `tools/macos/make_app.sh` -> `dist/OpenBA.app`. The first run clones
  DXMT and builds part of LLVM 15 into `third_party/` (1.7 GB on disk; the slow part, done once). Unit tests:
  `tools/build.sh unit` (`build/mac-arm64`). Game data: the Mac needs Banished 1.0.7's `WinData`
  (copy it from the PC; the app's folder picker or `--game-dir` points at it).
- **Windows exe, cross-built**: `brew install mingw-w64 cmake ninja`, then
  `tools/build.sh build [flavour] --cross` -> `build/cross-<flavour>/OpenBA.exe`
  (`tools/toolchains/mingw-w64-x86_64.cmake`; Homebrew mingw-w64 14.0.0 / GCC 16.2, UCRT).
  ~235 extra warnings from GCC 16 (mostly unused variables). It runs on the PC, not on the Mac.

---------------------------------------------------------------------------------------------

## 5. Repo rules that bump into the fork (open, the user decides)

1. `tools/build.sh run` (the gate) needs Windows: fine on the PC.
2. Extension settings are `ext.<id>=0|1` only; server address / room / password need string keys.
   DECIDED (2026-10-19, the user said not to wait on them): `neighbour.server`, `neighbour.room`,
   `neighbour.password`, `neighbour.name` in `settings.cfg`, read-only, when a game starts
   (`src/ext/neighbour/neighbour.cpp` ReadConfig). Since 2026-10-23 `neighbour.server` has no
   default, and the lobby has a Relay box that starts from it (the engine writes only int / bool
   settings, so a typed relay is remembered for the session and in the game's save, not in
   `settings.cfg`). Env flags stay banned (`Opt()`).
3. Class B/C are off by default and locked per game: fine, the user switches them on.
4. CLAUDE.md's goal is a faithful port: kept; CLAUDE.md now points here.
5. No game content in the tree: no conflict (the mirrored, tinted neighbour buildings use the user's own install; the server
   sees only names and numbers).
6. GPLv3: sharing the exe with the friend = distribution; the public fork covers source access.

---------------------------------------------------------------------------------------------

## 6. Next steps

1. DONE: the PC set up (§4); M0 (§7).
2. The user deploys the relay to their Cloudflare account (`tools/neighbour_server/README.md`:
   `npx wrangler login`, `npm run deploy`); both players point `neighbour.server` at it.
3. DONE (M1): the Neighbour panel, goods, families.
4. DONE (M2 leftovers, M3; §10), except the colour tint: it needs a copy of each building's
   material with one pixel-shader constant changed (`MaterialInstance` has no ported copy
   constructor; the constant names are in retail's shaders, found at run time). Then M4.
5. M1 follow-ups, when wanted: barter through a merchant boat at the trading post (the plan's
   original trade), an accept / refuse window for an arriving family, families walking in from
   the map edge rather than appearing among the townspeople.
6. Still ask the user before: pushing, force-pushing, opening a network port beyond 127.0.0.1,
   deploying the Worker. Do not post to the interop spec's threads or touch that repository.
7. DONE (2026-10-23, §11): upstream merged; save state on save tail v2; relay address a setting;
   protocol 2 (handshake, refuse / warn, seat tokens, one message list); the Mac's WebSocket client.
8. NEXT: the first Mac-against-PC game (`MAC_VS_PC.md`). The big unknown is whether the Mac and the
   PC build the same land from one seed (worldgen uses the platform's `powf`; see §11). The relay
   now refuses a town whose land differs, so the first join answers it.
9. LATER, only after 8 works and after checking the plan with the user: the two layer-3b additions
   the user agreed to in issue #1: a harvest lease (two towns cannot fell the same tree) and a
   periodic repair snapshot (drift is put right).

---------------------------------------------------------------------------------------------

## 7. M0 as built (2026-10-19)

- **Save plumbing** (`src/ext/savetail.*`): `RegisterPayload(id, writer, reader)`. An active class C
  extension's writer fills its manifest record's payload; `ExtSave_ReadTail` hands each payload to
  its reader (`DeliverPayloads`). The writer may run on the background-save worker. Still zero
  bytes with no B / C extension on. Test: `ext_savetail_payload_hooks`.
- **The extension** (`src/ext/neighbour/`, registry row `neighbour`, class C, off by default,
  formatVersion 1):
  - `protocol.*`: the JSON messages (a bounded parser that fails closed), `Sanitize` (printable
    ASCII for the game's fonts), `RoomUrl`, the save payload (room + last chat number seen).
  - `link.*`: the connection. One worker thread connects, sends the hello, writes the queue,
    pings every 25 s and reconnects (2 s doubling to 30 s); a reader thread fills the incoming
    queue. The main thread only queues and polls.
  - `link_platform.cpp` + `src/platform/{common/platform_websocket.h, win/websocket_win.cpp,
    posix/websocket_posix.cpp}`: WinHTTP's WebSocket client (`winhttp` linked); macOS has
    Network.framework's (`darwin/websocket_darwin.cpp`), Linux sockets + OpenSSL (2026-10-24).
  - `neighbour.*`: settings, the four seams (`ResetForGame(this)` / `SelectForGame()` in Load,
    `BeginFrame()` in Update, `EndGame(this)` in ~GameUpdateLoop, owner-checked like the class
    lock), and the event log rows.
- **Event log rows**: appended straight to `EventLog::entries` with our own text, colour (blue =
  chat, green = joins / leaves, amber = problems), icon `EventIcon0` and eventType 0x7E (no retail
  writer uses it; the pop-up files it under "other", on by default; retail's log window reads only
  colour / text / tile, so such a save still loads in retail). Not through `AddEvent`: that needs
  a string-table id.
- **The relay** (`tools/neighbour_server/`): see its README. Rooms of two seats, a password set by
  the first town, the last 200 lines kept, at most 20 replayed to a returning town, a flood guard,
  pings answered without waking the object. `selftest.mjs`: 10 checks. `fake_neighbour.mjs`: a
  pretend town.
- **Verified on the PC**: unit 1184 tests, 0 failures, 5 skipped (10 new); the gate
  (`/profile:faithful`) loads a new game with the extension off and no `[Neighbour]` line; with
  `ext.neighbour=1` against the local relay + the fake town, a new game joins the room, gets the
  lines, and a clean quit tells the fake town "has left" (exit in ~4 s, no hang log); an autosave
  holds the 19-byte payload and a load replays only lines newer than the save. Not checked by
  eye: the rows in the event log window (the logs show each one posted).
- **Not done**: sending chat from the game (no UI yet); the Cloudflare deploy (needs the user's
  account); a resave-gate golden under the extension (no `Gate.sav` on this PC).

---------------------------------------------------------------------------------------------

## 8. M1 as built (2026-10-19)

Simpler than §2 on purpose, so the two towns can exchange things now; the richer versions are
follow-ups (§6).
- **The Neighbour panel** (`src/ext/neighbour/neighbour_panel.cpp`, `src/ext/ui/Dialog/ExtensionsNeighbour.rsc`),
  since replaced by the Neighbor window (§17): N opens / closes it in a game with `ext.neighbour` on (not while a text box has the keyboard).
  A status line (room, the neighbour, parcels not yet sent / waiting), a chat box (Enter or Send;
  Esc keeps the text), goods (`<` `>` pick a material the town holds, `-` `+` the amount
  1..500, capped at the stock; Send goods) and the family that would move (Send this family).
  Modal, does not pause, and leaves the town's windows on screen (no `FirstDraw`; 2026-11-29, the
  players asked for it). The chat box is the New Game dialog's name box with an empty filter;
  `text_reader.cpp` learned `EditDescription` for it. Buttons are the shared Ok button's frame
  with our caption.
- **Goods** (`src/ext/neighbour/town.cpp`): sending takes the amount out of the town's storages at
  once (count minus reserved). Receiving puts it into storages that accept it and have room
  (largest fit per storage); what does not fit WAITS (saved) and is retried every ~10 s. Goods are
  named on the wire by their template path (`Template\RawMaterialPotato.rsc:resource`); an unknown
  path is dropped with a line in the log. No barter, no boat yet.
- **Families** (replaced by picking people, §17): "send" picks the town's smallest household that has
  an adult, never the town's last family, and removes it in one frame, children first (`EntityList::QueueDestroy`; a child
  whose last parent is removed first is buried by `CitizenComponent::OnRemove`). An arriving
  family becomes new citizens the way a birth makes one (a copy of a townsperson's template,
  `CitizenComponent::Initialize`, `RegisterEntity`), standing where a townsperson stands, the two
  adults married; they find homes and work like accepted nomads. Ages travel in the game's own
  age unit. No accept / refuse window, no walk from the edge yet.
- **Delivery that loses nothing**: every parcel has an id. The sender keeps it in its OUTBOX (saved)
  and sends it again on every join until the relay answers `stored`; the relay keeps it until the
  receiver's `ack`, and a resend with the same id is not a second parcel; the receiver remembers
  the last 128 ids it applied, so a repeat is acknowledged and dropped. One gap, as in any single
  player game: a parcel received and then not saved (the game quit without a save) is gone.
- **Save payload v2** (`protocol.h` SavedState, registry formatVersion 2): + outbox, received ids,
  waiting parcels. v1 saves (M0) still load.
- **Relay** (`tools/neighbour_server/src/index.js`): `parcel` -> `stored`, `ack`, parcels kept for an
  absent town (at most 64, 8 KB each) and delivered on its join. `fake_neighbour.mjs`:
  `--send-goods path:count`, `--send-family "age/gender/child;..."`, `/goods` and `/family` typed,
  and it acknowledges what it receives.
- **Tested on the PC**: unit 1186 tests, 0 failures (`ext_neighbour_parcel_bodies`, the v2 payload,
  the panel resource); relay selftest 16 checks; the faithful gate loads a new game with no
  `[Neighbour]` line. In game against the local relay and the fake town: a family of 3 arrived in
  a new game; 30 Potato arrived; an unknown material was dropped safely; the panel opened (N), its
  goods list matched the storage, Send goods sent 25 Firewood, typed chat with punctuation arrived;
  on the user's Save0 (36 citizens) Send this family sent a family of 1 and the town ran on with no
  crash. Not checked: capital letters typed (the test script could not send Shift for letters; the
  game's key table has them); a save / load holding a v2 payload in game (covered by the unit
  test only). `Save3.sav` crashes the port while loading, with or without the extension:
  `docs/known_port_issues.md` row 1433 (1331, then 1333, until upstream took those numbers).

---------------------------------------------------------------------------------------------

## 9. M2 as built (2026-10-20)

- **The Multiplayer lobby** (`src/ext/neighbour/lobby*.{h,cpp}`, `src/ext/ui/Dialog/ExtensionsLobby.rsc`):
  a Multiplayer button on the front-end menu (not the pause menu, not under `/profile:faithful`)
  opens a list of every room on the relay, with Room name / Password / Your town fields and Refresh,
  Create room, Join, Cancel. Asking the relay waits a few seconds at most, on the menu.
  - **Create room** remembers the room for the next new game and opens the game's own New Game
    dialog; pressing Ok there reaches `MainMenuDialog::StartNewGame`, whose first line (EXT SEAM,
    `Neighbour::BeforeNewGame`) creates the room with exactly the chosen seed and settings
    (generators by resource path). A refusal (a taken name, no network) goes back to the lobby with
    the reason; New Game's Cancel forgets the room (`ClearLobbyStart`).
  - **Join** asks the room for its seed and settings and calls `StartNewGame` with them.
  - Either way ext.neighbour is on for that one game (`Ext::SetRequested`, restored once the game
    has its lock): no settings.cfg editing. The relay defaults to the user's Worker
    (`lobby.cpp` DefaultServer); `neighbour.server` overrides it. A lobby game's save (payload v3)
    remembers its town name, password, relay and world hash and reconnects by itself.
- **The shared map**: the two towns' start spirals begin at 3/8 and 5/8 of the map
  (`StartTown_FindSpawnTile` EXT SEAM, `Neighbour::StartCentre`). The land's height hash
  (`[WorldHash] height f32`, worldgen EXT SEAM `Neighbour::NoteWorldHash`; it depends on seed, size
  and terrain only) is sent on join; the relay compares the two towns' and the event log says
  "the same land" or warns (different exe, mods or seed).
- **Land claims** (`src/ext/neighbour/shared_map.*`): every structure this town makes
  (`PlacementTool::CreateAt`, `DragPlacementTool` fields, the start town's `placeStructure`) claims
  its footprint, a road tile its tile (`Map::PlaceRoadCell`); the relay grants first come first
  served and tells the neighbour. This town keeps a byte per tile of what the neighbour holds:
  `Map::TestPlacement` (buildings, fields, the red / green overlay) and `Map::PlaceRoadCell` refuse
  those tiles. A structure's claim is released when it is gone (checked every ~5 s). A claim refused
  by the relay (two towns placing on the same tile in the same moment) is reported, not undone.
- **Mirrors**: every structure is reported (template path, position, rotation, model variant,
  footprint); the relay keeps the latest per id (`s<x>_<y>`, the footprint origin) and hands the
  whole set to a town that joins. The neighbour's are drawn as bare `Graphics::MeshInstance`s in the
  scene, the way the placement preview is drawn: not entities, so this town's manager never counts
  them and nothing can work on them. Trees and rocks (`NaturalResourceComponent`) under a mirror are
  removed in this copy (`QueueDestroy`).
- **Relay**: `create`, the Directory (`/lobby`), `hash` / `hashCheck`, `claim` / `claimed` /
  `claims` / `release` / `released` / `claimBlock`, `build` / `unbuild` / `mirrorEnd`. Local test
  connections (no outside address) are exempt from the 5-rooms-a-day limit. selftest: 33 checks.
- **Tested on the PC** against the local relay: the lobby listed rooms; Create made pclobby1 /
  pclobby2 with the New Game choices; Join as a second town built the same land (the same height
  hash on both, "the same land" in the log) on the other side of the map; the creator's start town
  (barn, stockyard, six houses) arrived as claims + 8 mirrors and was drawn, trees cleared, in the
  joiner's game (screenshot). Unit 1189 tests, 0 failures; the faithful gate unchanged (no
  Multiplayer button, no `[Neighbour]` line, the start town at the map centre).
- **Not done / not verified**:
  - Mirrors do NOT block paths yet: the save-safe way to mark tiles (the pathfinder's own blocked
    bytes, or terrain types restored before a save) is open.
  - No colour tint: `MeshInstance::_color` is the model scale, not a colour; the opacity written is
    not visibly honoured for buildings. A tint needs a tinted copy of the material.
  - Fences and bridges do their own checks: not yet claim-aware.
  - Structures already standing when a lobby save is loaded are not re-reported (the relay still
    holds their last state); mirrors always show the finished building, not its construction stage.
  - Placement refusal on the neighbour's land was not tried by hand (the code path is the game's
    own `TestPlacement`).
  - (2026-10-20: all but the tint are done; §10.)

---------------------------------------------------------------------------------------------

## 10. M2 leftovers and M3 as built (2026-10-20)

- **Fences and bridges** claim their land and are mirrored like any structure (EXT SEAMs in
  `FencedTool::CalcCost` / `RegisterWithList`, `BridgeTool` validate / `CalcPath`). A structure's
  id is its footprint origin plus a hash of its template (a fence post and its fence share an origin).
- **Construction stages**: a structure reports how far its model is (`built`, from the mesh index in
  its group); re-sent when it changes (checked every ~5 s); the mirror draws that stage's mesh.
- **A loaded lobby save** reports every structure standing again (`SharedMap::ScanExisting`).
- **Solid mirrors**: each building says which of its footprint tiles it blocks (`bm`, from
  `Map::cells[].blocker`); the neighbour's copy marks them in the PATH WORKER's own terrain bytes
  (`PathfinderThread::SetCellTerrain(cell, 31)`, a type no walk mask has), never in `Map::cells`, so
  nothing of it is saved and the real type comes back when the mirror goes. Citizens route round
  them; zones and regions do not know, so a target behind a mirror can cost a detour or a failed
  path, as any unreachable tile does.
- **Roads**: a road tile this town finishes (`Map::FinishRoadCell`, EXT SEAM at its end) is sent
  with its road type and the road tool's template; the relay keeps every town's road tiles and hands
  them to a town that joins. The neighbour's become finished roads here at once: the tile's road
  stamp as `PlaceRoadCell` writes it, then the game's own completion `FinishRoadCell` (terrain,
  heights, the road mesh); the road's ground type comes from the template's `MapDescription`, and
  its batch material is stored from the template's decal when this town has never laid that kind.
  Taking a road up works the same way. A tile where this town stands or is building a road is left
  alone.
- **The same forests**: in a lobby game the start scatter (`StartTown_SpawnResources`) runs on its
  own random numbers (the world's `m_random` swapped for the call), restarted per candidate tile from
  (seed, pool, tile), so a tile one copy skips cannot shift the others. Both games work out BOTH
  towns' real start sites with the game's own search (`NoteSpawnTiles`; the spiral can wander far
  from its centre) and keep a disk of twice the town size clear round each. The log line
  `[Neighbour] scatter: N resources away from the towns, fingerprint F` is the same on both PCs when
  the forests match.
- **Resource changes**: every natural resource freed (`EntityList::DrainRemovals` EXT SEAM: felled,
  quarried, mined out, cleared, gathered) is sent as (tile, template); the neighbour's copy removes
  the same one (`QueueDestroy`). A forester's sapling (`CreateNaturalResource` EXT SEAM) is sent and
  planted on a free tile. Natural spreading: each half of the map spreads in its owner's game only (seat
  0 the west, x < size / 2; seat 1 the east; `SharedMap::SpreadsHere`), which sends its new plants with
  their model variant; spreading in both copies doubled the forests and let them drift apart.
- **Nature sync** (`nature_sync.{h,cpp}`, `shared_map.cpp`): a change that never arrives (a relay that
  could not write, a full queue, a crash before a save) used to leave the copies apart for good. Every
  45 s (20 s after the neighbour arrives) the town that does not own a half asks its owner for that
  half's digest (`natSyncReq` -> `natDigest`: per 16 x 16 tiles, the count and an order-free hash of
  every natural resource's tile and template), asks for the blocks that differ (`natBlockReq` ->
  `natBlock`: each resource's tile, template, model variant and growth) and makes them match: extra
  plants go, missing ones come back as they stand at the owner. Requests travel in the queue of the
  town's own changes and answers in the owner's, so each side has the other's earlier changes first; a
  block the asking town changed meanwhile waits for the next round. Tiles either town claims (a field's
  crops, an orchard's trees) are left out on both sides: they are their structure's town's. A block that
  cannot be made to match (a lost rock cannot be put back) is settled until either copy of it changes.
  Logged as `[Neighbour] nature sync:` when the outcome changes. The relay passes the four messages
  through, keeps nothing, and drops more than 8 requests from a town in 5 s.
- **Plant ends**: a plant's natural end (its growth past a threshold each copy rolls, or frozen) is
  decided by one game, as its spreading: the half's owner, or the town whose structure holds the tile
  (`SharedMap::DecidesNature`, EXT SEAM in `GrowthComponent::Update`); the other copy keeps the plant
  until the removal comes. Before, both copies ended every plant and each died at the earlier time.
- **Replay order**: the relay stamps each resource record and replays the newest change per tile and
  template across both towns (a removal wins a tie between records from before stamps).
  The relay queues changes (the newest 20 000) for a town that is away. What the neighbour's changes
  did is logged every ~5 s when it changes (`[Neighbour] shared map: from the neighbour so far: ...`,
  with the last reason one was not applied).
- **Pacing**: the shared map sends at most 40 messages a second (a burst of 120); the relay's flood
  guard is now 600 a socket in 10 s (it was 30, which a town re-sending its buildings could hit).
- **Relay**: `road` (cell, type, ground type, template; `off` to take one up), `nat` (`rm` / `add`,
  cell, template), `bm` on `build`. selftest: 40 checks.
- **Tested on the PC** against the local relay, with a stand-in creator script: the game joined as
  town 2 and as town 1 of rooms with the same seed; both printed the same start sites and the same
  scatter fingerprint (10 909 resources). A building sent by the stand-in marked 40 tiles solid; 37
  road tiles arrived and were drawn as a dirt road beside the town (screenshot); 4 saplings were
  planted (the fifth hit the old flood guard); the game's own felled trees and gathered mushrooms were
  sent to the stand-in. Unit 1189 tests, 0 failures; the faithful gate unchanged (no `[Neighbour]`
  line).
- **Not done / not verified**:
  - No colour tint (§6 item 4).
  - Citizens walking round a solid mirror was not watched in game.
  - Both towns felling the same tree at the same moment can give its wood twice.
  - Saplings grow on each copy's own clock, so a tree can be ripe in one town and not the other.

---------------------------------------------------------------------------------------------

## 11. Protocol 2 and the Mac (2026-10-23)

From the interop working group (fran-cap/Banished-Interop-Spec: kickoff issue #1, PRs #2 and #4):
- **Upstream merged** (`e52d19590`): 134 commits, incl. the native macOS Metal port, CI on
  Windows / Linux / Mac and save tail v2 with class C codecs. 16 files clashed; resolutions are in the
  merge commit's message. The native Mac unit tests pass and the Windows cross-build links.
- **Save tail v2**: ext.neighbour is a `StateCodec` (`save_state.{h,cpp}`); our own
  `RegisterPayload` is gone. Payload v4 adds the seat token. Registry formatVersion 4.
- **No built-in relay**: `lobby.cpp`'s hard-coded `wss://openba-neighbour.spellpress.workers.dev` is
  gone; `neighbour.server` or the lobby's Relay box (`ExtensionsLobby.rsc` `editRelay`).
- **Handshake (layer 1)**: `handshake.{h,cpp}` (standard C++, unit tested) adds engine, engineVer,
  simBuild, dataHash, mods, exts and maxPlayers to every hello and create; `local_info.cpp` fills them
  from the running game once per process (the retail packages hashed with xxHash64, about a second).
  The mod list follows fran-cap's open proposal (name + size + optional xxHash64, load order) and is
  spelled in one place on each side, so it is easy to change. The relay applies the settled
  separate-town rules: protocol version and retail data hash refuse; sim build, engine and mod list
  warn (`compat`, to both towns). A different land (world hash) now refuses the second town instead
  of warning. Every refusal is `fatal`: the game stops retrying and says why.
- **Seats by token (layer 0)**: the relay hands a town a random token on its first join and seats it
  by that token from then on, never by name (it keeps a SHA-256 only). Pre-token rooms hand each named
  seat its token once.
- **One message list**: `NEIGHBOUR_PROTOCOL.md`. JSON for every control message; no binary frames
  (nothing is bulk yet).
- **The Mac's WebSocket**: `src/platform/darwin/websocket_darwin.cpp` (Network.framework; replaces the
  POSIX stub on Apple). Checked against the local relay: connect, hello, welcome with a token, ping /
  pong, a blocked receive released by Cancel, a refused port failing fast. `wss://` not checked yet
  (no internet relay was used).
- **Tested**: native Mac unit tests 1307, 0 failures (3 new: xxHash64 against python-xxhash's values,
  the mod list, the save codec; the lobby and saved-state tests extended); relay selftest 47 checks
  against `wrangler dev` (seat tokens, a v1 game refused, other retail data refused, another build and
  other mods warned on both sides, other land refused); the Mac app and the Windows exe build. Not
  run in game on either machine yet (the Mac has no game data yet).
- **First runs on the Mac** (2026-10-23, `WinData` copied from the PC's share to
  `/Volumes/DevSSD/dev/games/Banished`, a throwaway `--run-dir build/mac-run`): `dist/OpenBA.app`
  boots, autostarts a new game and runs (21 citizens, 2000+ frames, empty crash log). With
  `ext.neighbour=1` against the local relay and `fake_neighbour.mjs`, the Mac game connected through
  the Network.framework client, joined with protocol 2, both sides got the engine `compat` warning,
  the chat line arrived, 30 Potato went into storage and a family of 3 arrived. Mac facts for the PC
  to compare: data hash `72222e615f7910e3` (no mods enabled); seed 12345, Easy / Valleys / small /
  Fair (the autostart defaults): `[WorldHash] height f32=627a733aa4109739`,
  `tiles=f904233e641d5efa`.
- **Found and fixed**: a received family member older than the receiving citizen's rolled `maxAge`
  died of old age on arrival (the fake town's example ages 31 / 29.5 are far past this data's shortest
  lifespan, 12; adult at 2.0). `town.cpp` `ArrivalAge` now lowers an arriving age to 90% of the
  shortest lifespan the game can roll (`desc+0x38 - |desc+0x3c|`, the range `Initialize` rolls
  `maxAge` from), before `CitizenComponent::Initialize`, which stays untouched; the script's example
  ages are now 3.5 / 3.2 / 0.8. Re-run on the Mac: the two adults arrived at 10.8 and the town kept
  all 18 citizens through frame 900 (it fell to 16 before).
- **Found and fixed: a lost seat.** With seats by token, a town that joined and quit (or crashed)
  before saving lost its token, and the room then refused it for good (the old name matching had
  hidden this). Every token is now also written, as it arrives, to
  `<Documents>/Banished/neighbour_seats.txt` (`seat_store.{h,cpp}`, unit tested; the file I/O is
  `LoadSeatToken` / `RememberSeat` in `neighbour.cpp`, through `Platform::WriteFileAtomic`), and a
  hello without a token in the save, or the lobby's Join, sends the stored one. Checked on the Mac:
  join, quit without saving, start a new game: the same seat came back.
- **The same land on every platform**: a lobby room's shared map is built with the engine's ported MSVC
  maths (`MsvcLibm::Powf` / `Sinf` / `Cosf`) at the four places worldgen and the start spiral call libm
  (`worldgen_cells.cpp` falloff, the eee0 brushes in `worldgen_f390_erosion.cpp` /
  `worldgen_f390_rivers.cpp`, `StartTown_FindSpawnTile`). This fork first did that with a switch of its
  own (`ext/neighbour/world_maths.{h,cpp}`) for shared maps only; upstream then took the ported maths for
  every game (2026-10-26: `MsvcLibm::Powf` in worldgen, `Math::Scalar::SinCos` through `RtLibm` in the
  spiral), so the merge of upstream on 2026-11-29 removed the switch. The unit test
  `ext_neighbour_world_maths_same_bits_everywhere` pins a digest taken on the Mac, and CI on the fork
  (run 40050809557, 2026-10-24, all four checks green) printed the same `dddeb20c8806872b` on Windows
  (MSYS2 UCRT64 GCC) and Linux (x86-64 GCC): the PC computes a shared map exactly as the Mac does.
- **An unattended lobby (test aid)**: `neighbour.autolobby=create|join` in `settings.cfg` with
  `BANISHED_AUTOSTART`; a joining game takes the room's settings (`Lobby_RoomSettingsForJoin`, a new EXT
  SEAM at the top of `MainMenuDialog::StartNewGame`).
- **Two Mac games on one shared map** (2026-10-23, unattended, `build/mac-run-a` creating and
  `build/mac-run-b` joining, seed 4242): both built `[WorldHash] height f32=e4d1a072d1722c84`, found the
  same start sites (71,153 / 169,128) and the same scatter (9237 resources, fingerprint
  `0f9570638a4696fa`), said "the same land", drew each other's buildings solid, and the creator's felled
  trees left the joiner's copy; both ran 70+ s, empty crash logs. Odd but harmless so far: the creator
  counted 224 solid tiles from the joiner's buildings, the joiner 112 from the creator's (the counter
  may count a re-sent building twice); worth a look.
- **Upstream 1.0.1 merged** (`ce433466d`, 122 more commits; 4 small conflicts, see its message).
- **The relay deployed** (2026-10-23): this branch's relay (protocol 2) now runs on the user's
  Cloudflare Worker, `wss://openba-neighbour.spellpress.workers.dev` (a project-local permission rule
  allows `npx wrangler deploy` in `tools/neighbour_server`). Both machines use it; no port is opened.
- **Found and fixed: the relay turned every Mac away.** It accepted a WebSocket only when the
  `Upgrade` header was exactly `websocket`; macOS's Network.framework sends `WebSocket` (the value is
  case-insensitive, RFC 6455 4.2.1), so Cloudflare answered 426 and the game said "cannot reach the
  relay: Software caused connection abort". Earlier Mac runs used a local `ws://` relay, where it never
  showed. `index.js` now compares case-insensitively (`isWebSocketUpgrade`); the selftest (48 checks)
  sends `Upgrade: WebSocket` and wants a 101.
- **Two Mac games through Cloudflare** (2026-10-23, unattended, room `claude-test-live`, seed 4242):
  both connected over `wss://`, joined with tokens, built `[WorldHash] height f32=e4d1a072d1722c84`
  (the same as the local-relay run), said "the same land", drew each other's buildings and the
  creator's felled trees left the joiner's copy; 60 s each, empty crash logs. The room stays in the
  relay's public list until it has been idle 60 days.
- **A new Multiplayer screen** (2026-10-23, the user's pick of two mockups): rooms on the left in a
  scrolling list (the Mods dialog's list box, up to 200 rows shown) with a search box that filters by
  room or town name as you type; open rooms first, full ones dimmed; the picked room on the right
  (password, your town, Join room) or New room; the relay folded into the header (Change relay).
  Layout `ExtensionsLobby.rsc`, controller `lobby_panel.cpp`; the text reader now names the list box's
  size fields (`_requestedWidth` / `_requestedHeight` / `_barSize`). Test aid:
  `neighbour.lobbyview=join|new` opens the screen on the first room's Join panel or on New room
  (with `BANISHED_AUTOMENU_BUTTON=14`). Checked on the Mac by each part's laid-out rectangle in all
  three states (the menu has no screenshot, and this session may not record the screen).
- **American spelling on screen**: "Neighbor" in every text a player sees (the screen, the Neighbor
  panel, the event log, the relay's messages, the Extensions list). Internal names stay as they are:
  settings keys (`neighbour.server`), the extension id and save codec, file names, the protocol, the
  `[Neighbour]` log prefix, and the relay's seat and password hashing.
- **Mac trackpad**: tap to click (and the two-finger tap) now reach the game (`mac_keymap.h`).
- **Found and fixed: the lobby did not know your own rooms** (the user, 2026-10-24: back in the room
  they had made, the screen offered to join it as the neighbor). The screen now reads the seat file
  (`seat_store.h` `FindSeatInRoom`) at each Refresh: rooms this machine holds a seat in are listed
  first and tagged "yours", and picking one shows "Your room" as that town with **Load saved game**
  (the game's Load screen: a save carries its room and seat) and **Start over as <town>**. Starting
  over is a new game in the same seat; its first hello says `fresh`, and the relay drops what the old
  game left in that seat (buildings, roads, land, queued resource changes) and tells the neighbour
  (`NEIGHBOUR_PROTOCOL.md` hello; selftest 50 checks). A town that later loads an older save sends its
  buildings and land again on joining, so nothing is lost for good.
- **Fixed: changes made offline were lost on quitting.** Roads, resource changes (trees felled or
  planted), structures that are gone and land to give back wait in the shared map's queues while the
  relay cannot be reached; a town that quit before reconnecting lost them, and the neighbour's copy
  drifted. They now go into the save (neighbour payload v5, `protocol.h` `SavedState` `map*`; v4 saves
  still load): `SharedMap::SaveWaiting` copies them into the saved state from the frame when they
  change (the save may be written on the save worker), and a loaded lobby save queues them again
  (`RestoreWaiting`, after `ScanExisting`). Checked on the Mac against a local relay: a town made a
  room and saved; with the relay down it loaded, played (citizens felled trees) and saved; with the
  relay back it loaded, logged "8 change(s) ... from the save wait for the relay" and sent them, and a
  second town joining then received all 13 felled trees and the town's 8 buildings.
- **The lobby remembers the relay**: a relay typed under Change relay that answers is written to
  `settings.cfg` (`neighbour.server`) at once (`lobby_panel.cpp` `RememberRelay`, the settings map's own
  insert and `WriteSettings`), so each machine types it once. Test aid `neighbour.lobbyrelay=<url>` fills
  the box as if typed; checked on the Mac (a run with no relay saved ended with it in settings.cfg).
- **The first game against a real Windows PC** (2026-10-24, a friend's PC, vanilla, one land): both
  joined through the Cloudflare relay and played ~30 minutes. Found: a room using a mod's map size
  (Colonial Charter's extra-large) never shows in the room list (`ReadSettings` takes sizes 0..2);
  neither town sees the other's citizens (by design: only structures, roads and resource changes are
  shared); pausing pauses one town only (shared pause: next).
- **Found and fixed: demolishing a building crashed the game.** `SharedMap::Mine::entity` is a plain
  pointer that the entity's free does not clear, so the periodic check (`Tick` -> `BuiltPercent`) read
  a demolished building after its free (SIGSEGV, the user's Mac, the moment the builders finished
  taking a half-built house down). The structure is now dropped in `NoteRemoved` (the EXT SEAM in
  `EntityList::DrainRemovals`), before the free, through a pointer -> id map; the neighbour gets the
  `unbuild` and the land back, which never happened before. Checked on the Mac: a neighbour's house
  mirrored and then unbuilt, no crash.
- **Shared pause** (the user's ask after the first game): the toolbar's pause / play and the pause key
  write `PlayerToolManager::paused`; the frame watches it and sends `pause` on a change, and the
  neighbour's game does the same (event log: "<town> paused the game." / "carried on."). Sent again on
  arriving or joining while paused. Game speed is not shared.
- **The neighbour's villagers, seen** (`walkers.{h,cpp}`, the user's ask): once a second while the
  neighbour is online, each town sends its citizens' render position, yaw, the clip on their newest
  animation layer, mesh group, size and clothes (`walkers`, passed on by the relay, kept nowhere); the
  neighbour draws each as a see-through `MeshInstance` of the citizen model, its clip on a layer of its
  own (not the instanced pose pool, which moves with the town's sim clock), gliding to each sample over
  a second, standing still while paused, gone 4 s after the last sample or when the neighbour leaves.
  Checked on the Mac with a scripted neighbour: the game sent 20 villagers a second, drew the 20 it was
  sent ("villagers: 20 of the neighbour's shown"), applied a pause and its end, ran on with an empty
  crash log. Not yet seen on screen.
- **Fixed: a refusal mid-game freed the mirrors without taking them out of the scene** (a use after
  free on the next draw). `SharedMap::Stop` removes them from the scene first; the refusal path calls it.
- **Linux joins** (for a player on Linux): `src/platform/posix/websocket_posix.cpp` is a real client now
  (sockets + OpenSSL, TLS 1.2+, the system CA store; pure parts in
  `src/platform/common/websocket_frames.{h,cpp}`, unit tested). Tested on the Mac against the live relay
  (room list only), a local relay, a scripted server and TLS refusal hosts, under ASan / UBSan / TSan;
  not yet run on Linux. The Linux build now needs OpenSSL 3 (`libssl.so.3`) to start.

---------------------------------------------------------------------------------------------

## 12. Continents (2026-10-24)

The user asked for an island map, then settled on "continents": big separate lands, not small
islands. Two mockups were shown (a sea down the middle; then the sea all round); the user picked
**two lands each ringed by sea, the wide sea** (about 45 tiles between them on a small map, 90 on a
large one), with nomads landing on the coast.

### The map
- **Shape** (`src/ext/neighbour/continents.{h,cpp}`, standard C++): two lands side by side, west and
  east, or north and south (the seed picks), each a rounded rectangle whose coast wanders (four
  octaves of value noise from integer hashes of the seed; up to 30 tiles on the outer side, 14 on
  the side facing the other land). Two smooth limits keep the sea between them at least 20 tiles
  wide and the playable map's edge always 4 tiles out at sea. `LandDistance` is the signed distance
  to the nearest coast. Each land is a quarter to a third of the playable map. Only `+ - * /` and
  `sqrt` on floats, no libm: the bits are the same on every platform.
- **Worldgen** (`continents_world.cpp`, EXT SEAMs in `wg_HeightmapPipeline_f390`): the coastline
  stage is replaced by the **sea lane**, a straight path 0 down the middle of the sea from one edge
  of the terrain to the other (the trader boats' route: `boatcomponent_route.cpp` sails in along
  path 0 and A*s through water to the dock, and the sea joins every coast). The rest of retail's
  stages run as usual and make the lands' hills, valleys, rivers and lakes; after the paths stage,
  rivers are cut to their longest stretch on land and lakes whose middle is at sea are dropped
  (`KeepRiversOnLand`); after the last smoothing, `ShapeCoasts` gives every vertex
  `CoastHeight(h, d)`: land more than 18 tiles inland is untouched, hills near the coast come down
  to a flat buildable beach (0.3) for 6 tiles, anything lower than the beach (a river, a lake)
  stays, and at sea the floor drops to -2.5 within 5 tiles.
- **The sea's water** (`AddSea`, EXT SEAM in `WorldGeometry::BuildWaterMesh`): Banished draws
  water only along paths and round lakes, so the sea is added as more lake ranges (mode 0x8000, the
  lakes' material): every underwater cell at sea (b260 phase 2's test, corner <= -0.75), at the next
  lake's level, full water (weight 255), in pieces of 128 cells (16-bit indices), an all-sea 8x8
  block as one quad. Lakes' own boxes are left to them. The sea lane's river strip (body 0) is
  emptied: it is a route, not a river. The water mesh is saved with the map, so a loaded game
  needs nothing new.
- **Starts**: `StartCentre` puts each town's spiral in the middle of its own land (town 1, the
  room's maker: west / north), and `StartTileAllowed` (EXT SEAM in the spiral) refuses tiles on the
  other land, so the search never crosses the sea. `[Neighbour] continents: town 1 starts on its
  own land: yes, town 2 on its own: yes` follows the `start sites:` line.
- **Nomads** (`NomadLanding`, EXT SEAM in `ImmigrationComponent::Spawn`): on a map whose corners
  and edge middles are all water (no retail map: its rim is >= 2.0) in a game with ext.neighbour,
  a group comes ashore on the town's own coast: a random direction from the Town Hall, walked to
  the open sea (12 water tiles in a row), the last walkable tile before it; `FindSpawnCell` then
  looks round it as it looks round an edge point. It works from the map alone, so a loaded game
  needs no saved state.
- **The room**: New room has a **Map** row, One land / Continents (`ExtensionsLobby.rsc` `fieldMap`).
  The choice rides in the room's `terrain` setting as a prefix, `continents:<the TerrainGenerator's
  path>` (`Continents::JoinMap` / `SplitMap`; `RoomSettings::map`), so neither the relay nor the
  protocol changed. A game that does not know the prefix cannot load that path and refuses the room
  ("doesn't have the room's map") instead of building other land. The list shows "Continents
  (Valleys)". Test aid: `neighbour.map=continents` in settings.cfg makes an autolobby create (and
  `neighbour.lobbyview=new`) pick it.
- Single-player and one-land rooms are untouched: every seam does nothing unless the new game is a
  Continents room's (`Continents::SetForGame` from `ResetForGame`), and `NomadLanding` needs
  ext.neighbour on and a map ringed by sea.

### Tested
- Unit tests on the Mac (release tree): 1416, 0 failures, 17 skipped. New
  (`tests/unit/ext_neighbour_continents_test.cpp`): the map type in the terrain setting; two lands
  ringed by sea for 8 seeds x 3 map sizes (the playable edge at sea all round, the boats' lane in
  deep water edge to edge, the middle of the sea never land, each start on its own land and not the
  other, each land 15-40% of the map); the coast profile; nomads coming ashore on a made-up map
  (over a river, round a coastal mountain, none from the open sea, a retail rim is not "ringed");
  `ext_neighbour_continents_same_bits_everywhere`, digest `fc32ec476b6efe5c` on an arm64 Mac. CI on
  the fork (run 40107857180, 2026-10-24, all four checks green) printed the same digest on Windows
  (MSYS2 UCRT64 GCC) and Linux: a PC builds a Continents room's land exactly as the Mac does.
- **Two Mac games, one Continents room** (unattended, a local relay from `wrangler dev`, room
  `continents-test-1`, seed 4242, `build/cont-run-a` creating with `neighbour.map=continents`,
  `build/cont-run-b` joining): both said the sea runs east-west (town 1's land north), built
  `[WorldHash] height f32=e2e908db20d3a6f6`, drew the sea in 16 pieces (10199 vertices), found the
  same start sites (128,72 / 106,208), each on its own land, the same scatter (7845 resources,
  fingerprint `915f7bee19ad14d0`), and said "the same land"; the joiner's copy lost the 26 trees
  town 1 felled. About three minutes each, empty crash logs.
- Screenshots (`BANISHED_SCREENSHOT_AT`): town 1 by its coast, the sea drawn as water, a river
  running to the beach; an overview without fog (seed 12345: the sea runs north-south, the lands
  west and east) showing both lands, the sea between and round them, rivers inland.
- New room's Map row: checked by its laid-out rectangles (a temporary dump): label, the two
  buttons side by side, the note, then Create room, nothing overlapping, the screen's size unchanged.
- An ordinary single-player game is unchanged: seed 12345 still builds `627a733aa4109739`, tiles
  `f904233e641d5efa`, and prints no Continents line. `tools/acceptance/acceptance.sh`: 0 off target.
- **Not checked yet**: nomads coming ashore in a running game (they need a Town Hall and empty
  houses; the walk is unit tested); a trader boat on this map (the route code is unchanged and the
  sea joins every coast); the Mac against the PC on a Continents map in a real game (CI says the
  maths agree); picking One land / Continents by hand; whether a bridge can span the sea.

### Continents: known problems (the user's first real game, 2026-10-24; tabled)
- The land looks wrong overall ("super weird").
- On vanilla terrain the coasts tend to be lined with mountains, which gets in the way of building.
- Lakes are cut off halfway ("weird cut off half lake things"), most likely where `KeepRiversOnLand` /
  `ShapeCoasts` trim water at the new coast.
The user's call: it needs a lot more work, later. One land stays the map to use until then.

---------------------------------------------------------------------------------------------

## 13. After the second game (2026-10-24)
The user's list after a Colonial Charter game (Mac against the friend's Windows PC, room `cc-crows`):
the neighbour's people, stockpiles and roads not seen, the soil under the neighbour's fields not seen,
pause and speed not shared, and after the friend crashed and loaded an older save the two maps
disagreed (her old buildings still showed on the Mac).
- **People and pause**: the PC ran a build from before villagers and the shared pause (the Mac's log
  had no villager or pause line from her). Both need v1.1.0 or newer.
- **Fixed: the neighbour's ground was never drawn.** Stockpile yards, crop field soil, orchards,
  pastures and building foundations are terrain decals (`DecalComponent`, the template's
  `DecalDescription`), and a mirror drew only the model; a stockpile has none, so it showed nothing at
  all. `build` now carries `dec` (the footprint as `MapComponent` holds it, its rotation and decal
  state), and the mirror paints the same decal (`WorldGeometry::AddDecal`, as `DecalComponent::OnAdded`
  does), a little see-through; it goes with the mirror. Older relays drop `dec`; older games ignore it.
  Checked on the Mac with a scripted neighbour: 8 grounds painted for 8 start-town buildings ("8
  ground(s) painted" in the shared-map line). Not yet looked at on screen (the screenshot hook did not
  fire on the Mac).
- **Roads**: on an unmodded game a finished road tile is sent (checked: 14 of 14 reached a scripted
  neighbour; builders are needed, `BANISHED_BUILDERS`). None arrived in the Colonial Charter game, and
  that is not explained yet: the road type is CreateRoadDescription's bool (0 stone, 1 dirt), so a mod
  cannot add a third. If that mod's roads are structures (its corduroy and gravel roads have footprint
  decals), they now draw through their ground. A road finished after a load was sent with no template
  when the road tool had not been used since; it now falls back to the game's own road of that type.
- **Shared speed**: `speed` (`x` 1..100), passed on by the relay like `pause`. The frame watches
  `PlayerToolManager` +0x34 (the toolbar's speed buttons, a disaster slowing the game to 1x) and sends a
  change; the neighbour's game takes it ("<town> set the speed to 5x."). A town arriving is sent the
  speed of the one already there. Checked against a scripted neighbour both ways.
- **Fixed: loading an older save left the neighbour's map out of date.** A loaded game's first hello
  now says `reload`: the relay drops the seat's buildings, roads and land as for `fresh` (but keeps the
  resource changes waiting for the town), the town sends its buildings and claims again on `welcome`,
  and its roads at the neighbour's `mirrorEnd` (`SharedMap::ScanRoads`: a claim per row run of road
  tiles on land the neighbour does not hold, a `road` per finished one). Test aid
  `neighbour.testreload=1` takes every join as a reload (an unattended save does not work in a lobby
  game). Checked on the Mac: a town built 14 road tiles, the relay restarted, the town came back with
  "the loaded town's roads again: 28 tile(s) claimed, 14 finished sent". selftest 55 checks.
- **Not done**: "when you lay a road you can't tell" (the planned road not visible after the drag) is
  not looked into; the friend's crash needs her `standalone_crash.log`.

---------------------------------------------------------------------------------------------

## 14. The restate (2026-11-26)
A change sent down a line that died without closing was lost for good. A demolition, land given back
or a road change never reached the relay, and a removal the relay sent never reached the town. The other
map kept a building that was gone, or held land that was free, until one town loaded a save or started
over. Both machines lost their line once in the hour at 10x (TWO_PLAYER_TESTING.md, 2026-11-25); only
the nature sync mended anything then, because neither town was building.
- **The game notices a dead line in 60 s** (`link.h` `deadMs`): it pings every 25 s, busy or not, and
  the relay's auto-response answers at once, so 60 s of silence means the line is dead. It closes it and
  connects again.
- **Every join replays the neighbour whole.** Mirrors (`mirrorEnd`) and land (`claimBlock`) already
  were. Roads now end with `roadsEnd` `count`, and the game takes up the neighbour's road tiles it holds
  that the replay did not name (on land the neighbour holds, the same test ScanRoads uses).
- **The town restates itself** (`restate.h`, NEIGHBOUR_PROTOCOL.md `inv` / `want`): 15 s after every
  welcome and once a minute after that, it sends its whole list (structures with their stages, finished
  road tiles, land). The relay takes down what its record holds and the list does not name, telling the
  neighbour, and gives back a taken-down building's land. It claims free land the list names, and asks
  with `want` for what it lacks or holds at another stage. A list that matches writes nothing (no storage
  rows), so the once-a-minute check costs reads only. Road tiles keep their land once laid, as before. A
  relay eviction that lost a few seconds of records is put right within a minute too.
- Checked on the Mac (2026-11-26): the game, a relay in the middle that can silence a line, and a
  scripted neighbour, on a local relay:
  - The line was silenced while the neighbour took up 2 road tiles and removed its house. The game said
    "the relay went quiet" 60 s after it last heard anything, rejoined in 2 s, removed the house
    (mirrorEnd) and took up the 2 tiles (roadsEnd 3), keeping the 3 that stand.
  - A house and a road were planted in the relay's record under the game's seat, which is what a lost
    demolition and a lost road removal look like. The game's next list took both down within a minute:
    the neighbour got `unbuild`, `roadsOff` and the house's land `released`.
  - An older stage of one of the game's buildings, planted the same way, was asked for (`want`) and sent
    again.
  - relay selftest 81 checks; unit tests for the list's parts, row runs, stale roads, the `want` lists
    and the dead-line check.

## 15. Mirrors look as their owner sees them (2026-11-27)
The first game between two Windows PCs (TWO_PLAYER_TESTING.md, 2026-11-27 evening) found four ways the
neighbour's town looked different here than in its owner's game:
- **A site waiting for its materials drew its first foundation stage.** Its owner sees only the dark
  ground: BuildComponent hides the site's model (mesh index -1) until every material is in. The stage
  sent read the hidden model as stage 1. It is now 0, and a mirror at 0 draws its ground alone
  (`mirror_look.h` `StagePercent`, `StageOf`).
- **Bridges, and a mod's walkways and piers, drew nothing.** Such a structure is a whole with no mesh of
  its own and pieces that are entities of their own (MultiObjectComponent's children). The bridge tool
  registers the pieces first and reports only the whole, so the pieces were never sent. NoteStructure
  now reports a whole's pieces with it (the fence tool already reported its pieces), and each piece is
  mirrored, built and taken down as any structure is.
- **Stockpiles drew their yard but not their goods.** A stockpile draws a pile on each footprint tile
  (StorageDisplayComponent), each a mesh of the good's model for how full the tile is. The owner sends
  which good and which mesh each tile shows (`piles`, NEIGHBOUR_PROTOCOL.md), when they change and every
  minute; the relay keeps none of it.
- **Livestock were not drawn.** The villager samples (`walkers`) now carry this town's livestock too, in a
  pasture or roaming free (a start's cattle), found by a walk of the entity list every few seconds.
  An animal's model colour is its size in all four channels, so the fourth goes in hundredths (it was
  a whole number: a villager's clothes index).
- Checked on the Mac (2026-11-27): two games in one room on a local relay. The neighbour's start
  stockpile showed its piles, and its chickens followed their owner's. A log cabin site placed by the
  neighbour drew only its dark ground on both. A wooden bridge across a channel (3 pieces over 6 tiles)
  was reported with its pieces, and once built it drew on the neighbour's map as on its owner's. With
  the colour change, a third room: the neighbour's sheep, lambs smaller, stood as on their owner's map.
- Not fixed here: Remove Roads takes up no finished road (TWO_PLAYER_TESTING.md, 2026-11-27).

## 16. The neighbour's bridges and walkways carry your citizens (2026-11-29)
Found in the second Windows game: one player built a docks-mod walkway halfway across a river, the other
finished it from the far bank, and neither town's citizens would cross the whole of it.
- **Why.** A bridge or walkway makes water walkable by stamping a walkable terrain type on its tiles
  (MapComponent::AddToMap, through Map::SetTerrainType, so the zones, the regions and the path worker all
  see it) and gives citizens its deck to walk on (FloorComponent: a pick mesh in the map's picking scene
  and the tiles' floor counts). A mirror drew the neighbour's half and did neither: in each town the
  other half was water.
- **Now.** The owner sends the tiles its structure makes walkable (`wk` in `build`: those walkable in its
  map whose own ground, Map::ClassifyTerrain, is not), again when the structure is finished. The mirror
  stamps the same types through Map::SetTerrainType and adds the template's FloorDescription deck at the
  structure's transform (a bridge's from the start, as `_addOnCreate` does; another's once built). Both
  go when the mirror does, the tile's own type coming back.
- **Saves.** A mirror is not saved (the neighbour sends its structures again on every join), so neither
  is what it stamps: Map::Serialize's EXT SEAM (`SharedMap::BeforeMapSave` / `AfterMapSave`) writes those
  tiles' own types and the floor counts without the mirrors' decks.
- **The relay** passes `wk` from this date on (`tools/neighbour_server`, a selftest check); an older relay
  drops it, and the towns play as before.
- Checked on the Mac (2026-11-29): two games in one room on a local relay. The bridge harness built a
  wooden bridge of 7 pieces over 21 tiles of water by one town; the other drew it with its 21 tiles
  walkable (type 9, the bridge's own) and 7 decks. Its save held the water (type 7) and no floor there
  (BANISHED_CELL_DUMP), and after loading it and joining again the bridge was walkable again. Not seen:
  a citizen of the other town walking across (the bridge was far from its town, over a lake its
  citizens could walk round), and the mirror going when its owner takes the bridge down.

## 17. The Neighbor window and picking who moves (2026-11-29)
After the first two-player game the user asked for "a more delightful menu ... more like a structure's
menu", and to "specifically pick which citizens to send". N now opens a building's window, not a modal box.

**The window** (`ExtensionsNeighbour.rsc`, `neighbour_panel.cpp`). Built from the game's own pieces by
reference (nothing copied): the title bar every building window has (`StandardDialog.rsc:titleBar`, its
drag handle and close button) with the Trading Post's handshake icon added before the title, a status line
(who the neighbor is, whether they are here, parcels not yet sent or waiting for room), and the building
windows' tab control (`StandardDialog.rsc:pageTab`) with the stockpile's tab button:
- **Goods**: one row a material the town holds, as the Trading Post lists them (`Trade.rsc:labelItem`, the
  stored count, a spinner; the Town Hall's small icons): set amounts, Send goods. Every material set
  above 0 goes in ONE goods parcel (up to 16 kinds, the parcel's limit). The line beside the button says
  what will go, then what went.
- **People**: every citizen, house by house, the homeless last; a row is a check box and a house's
  resident cells (name, gender, age, work as the house window names it) and how they belong to their
  family ("Wife of Tom", "Daughter of Anna and Tom", "Single"). A line under the list says why a click
  was refused, or what the move does to the families; the button says how many go.
- **Chat**: the newest twelve lines of the exchange (the neighbor's words in the chat blue, ours in white,
  parcels sent and received in grey), and the line to type in with Send. The event log still has
  everything.

**Decisions.**
- *Not modal* (no dialog flags), like the game's building and utility windows: the town runs, the world
  and the other windows take clicks. N toggles it (not while a text box has the keys), the X closes it,
  the title bar drags it. It first opens centred near the top of the screen, then where it was last
  dragged, for the rest of the game.
- *Typing*: while the chat line (or a spinner's number box) has the keys, the engine's text-input latch
  (EditElement, `KeyMap::_suspendCount`) mutes every game key binding, so typing "n" or a space does not
  close the window or pause. Enter sends the line; Esc or a click elsewhere ends the typing and keeps the
  text.
- *Esc*: over a building window Esc opens the game's menu (checked in the port: the stockpile's window
  stays, the menu opens), so it does the same here. One exception: an Esc (or Enter) that ends typing
  would drop the latch in the middle of the frame, before the toolbar's menu button reads the same press,
  and open the menu as well. The window holds the latch one more frame on that press
  (`HoldLatch`, released by `PanelPollHotkey` next frame), so that Esc only ends the typing.
- *The rules of a move* (`people.h`, unit tested). What a departure does is `CitizenComponent::OnRemove`:
  a child is linked to one parent; when that parent leaves, the children go to its spouse, and with no
  spouse every child still under age dies. So: a child goes only with one of its parents (picking a child
  alone is refused, naming the parents); picking a child's last staying parent picks the child too, and
  un-picking a child whose parents all go is refused; un-picking a parent un-picks the children left with
  no parent going; the town's last adult is never picked. A spouse who stays is told ("Tom's wife Anna
  stays: they part"): the marriage ends, as OnRemove clears both links. Adult children may go alone.
- *How they travel*: one family parcel per household (a married couple, or one adult, with the children
  going with them), adults first. That is exactly what a family parcel already meant, so any receiver,
  an older build too, marries the two adults and gives each child its parent, and nobody arrives married
  to the wrong person (the old "send this family" sent a whole house, adult children included, and the
  receiver married its first two adults).
- *Names travel* in an optional `names` field of the parcel ("Anna;Tom;Mia", NEIGHBOUR_PROTOCOL.md): the
  body is unchanged, so an older build reads a new parcel as before and names the newcomers itself; a
  relay that does not know the field drops it (the family still arrives, named by the receiver). The
  relay keeps and passes on the names now (`cleanNames`, selftest +5 checks). Names are NOT in the save
  payload (still v5, so saves still load in older builds): a family parcel restored from a save, still
  unsent, arrives with names the receiver gives.

**Pieces.** `text_reader.cpp` learned `SpinnerDescription` and `NumberDescription` (their Serialize
slots, none named), to give the Trading Post's spinner and count our tool tips. Our own Chat tab icon
(`NeighbourChat`, `tools/ext_icons/neighbourchat.py`; the game has no speech icon); the other icons are
the game's, by name (`TradeTab`, `StorageTab`, `ResidenceTab`). `fake_neighbour.mjs` prints received names
and sends them with `--names "A;B;C"` before a `--send-family`.

**Tested on the Mac (2026-11-29)**: unit tests (6 new for the rules and the names), the relay selftest
(87 checks), and a new game against a local relay and the fake town: 75 Firewood and 10 Iron in one
parcel reached the fake town; a couple with their child went as one household and a man whose wife
stayed as another, with their names; the fake town's named family (a couple and a child) arrived as
"Oskar, Greta and Lina", married and the child theirs; a child alone was refused, the second parent took
the children along, a split couple was explained; chat with capitals and punctuation arrived; typing
"n" did not close the window; Esc while typing kept the text and did not open the menu, the next Esc
opened it, and the window and its text were still there after. Not tested: Windows and Linux builds,
a real second game (the fake town acknowledges but does not apply), a save and load with the window
open, and moving many households at once (each is its own parcel; the relay holds 64 per town).

## 18. Livestock and seeds (2026-11-29)
The user: "we'd also like to be able to send livestock and seeds". Their calls: **animals move** (the picked
animals leave the sender's pastures and arrive in the receiver's town), **seeds copy** (the receiver gets the
crop or orchard kind, the sender keeps it).

**Where the game keeps them.** The town's agriculture list, CitizenBehavior +0x120: every crop, orchard tree
and livestock kind a farm, orchard or pasture may be set to (the start's, and what was bought). A merchant's
seed or livestock purchase (TradeUI::OnTradeButton, 0x140081420) appends the template to it with
CitizenBehavior::RemoveEntity (0x140091a20, a misnomer: the append-if-absent), and for livestock also calls
TradeComponent::SpawnPurchasedLivestock (0x14005ace0), which puts the animals on the trading post's ground,
roaming free; a pasture of that kind with room adopts them (PastureComponent::AdoptWanderers).

**Seeds** (`town.cpp` GiveSeed): a kind the receiver lacks goes on its list through RemoveEntity, exactly as a
bought seed. A kind it has changes nothing; one its game does not know (or that is not a seed: it must carry a
SelectDescription, which the farm windows read, and a NaturalResourceDescription) is reported and dropped.
Nothing is lost: the sender keeps its seeds.

**Animals leave** (`town.cpp` TakeLivestock) as one dying of old age does: EntityList::QueueDestroy
(0x1400c49d0, the path AnimalComponent::Update's death takes), which yields no meat or hide (a herder's cull
does); LivestockComponent::OnRemove takes each off its pasture. Which ones (`farm.h` PickAnimals): those
roaming free first, then one at a time from the pasture holding the most of that kind, its newest first, so a
small herd keeps its animals longest. The animals' ages and sexes do not travel: a purchase rolls them too.

**Animals arrive** (`town.cpp` GiveLivestock) as a merchant's do: the kind on the list first (RemoveEntity),
so a pasture can be set to it, then only as many as the town's pastures of that kind have room for (`farm.h`
Room: their free places less the animals of that kind already roaming free, which a pasture adopts first).
With a finished trading post they come through SpawnPurchasedLivestock; a town without one gets them in the
pasture itself through PastureComponent::SpawnLivestock (0x140128670) with no parent, retail's fresh
stocking (the debug menu's "fill pastures"), since a purchase needs a post to land at.

**Waiting and refusal.** What finds no room waits in the receiver's waiting list, as goods that do not fit
in storage do: saved with the game, tried again every ~10 s, the status line counting the animals ("6
animals wait for a pasture"), the event log saying what they wait for. The sender never loses them: they
are in a parcel from the moment they leave (outbox, then the relay, then the receiver's waiting list, each
saved). A kind the receiver's game does not know is **sent back**: a livestock parcel of its own, id
`r_` + the original's (`protocol.h` ReturnedParcelId); a return that cannot be kept either is not sent
back again. A receiver whose waiting list is full (64 parcels) sends animals back rather than drop them.

**Which seeds the window offers.** Each town tells the other which crop and orchard kinds it has (`agri`,
NEIGHBOUR_PROTOCOL.md): on joining with the neighbour there, when it arrives, and when the list changes
(checked every ~5 s). The window then lists only the seeds the neighbour lacks (`farm.h` SeedsToOffer);
until it has heard (the neighbour away, or on an older build) it lists all of ours, and the receiver keeps
what it has. A seed sent counts as theirs at once, before their next list.

**The window.** Goods tab: the materials' box is shorter, and under it the seeds the neighbour lacks, a
check box each (the People tab's) with the farm windows' icon and name (the kind's SelectDescription); the
tab's one button (now "Send") sends the goods in one parcel and the picked seeds in another. A new
**Livestock** tab between Goods and People: one row per kind the town keeps, the goods row's pieces (icon
and name, how many it keeps in its pastures and roaming free, a spinner) and Send animals, every kind set
above 0 in one parcel; a line says they leave at once and wait at the neighbour's until a pasture has room.
The game has no livestock tab icon: the tab shows the icon of an animal the town keeps (the stockpile's
without one).

**Protocol.** Two new parcel kinds, `livestock` (the goods body: `path:count,...`) and `seeds` (`path,...`),
and the `agri` message. An older relay refuses the new kinds ("unknown parcel kind": the parcel stays in
the sender's outbox and is offered again on every join) and drops `agri`; an older game ignores both
(it leaves the parcel unacknowledged, so the relay keeps it). The relay now checks the new bodies as the
game reads them, keeps and passes the parcels as any other, and passes `agri` on, keeping nothing (selftest
+10 checks, 97).

**Saves.** No new payload format (still v5): the outbox and the waiting list hold parcels of any kind.
Every save without such a parcel in flight still loads in older builds; one holding a livestock or seeds
parcel not yet sent, or animals still waiting, does not (an older build knows only goods and family and
calls the neighbour state damaged). A new format would have shut out every new save instead.

**Tested** (Windows, 2026-11-29, without the game: the user was playing): the debug build; unit tests
(1507, 0 failures; 6 new in `ext_neighbour_farm_test.cpp`: room, which animals go, the seeds offered, the
kinds on the wire, the parcel kinds and a return's id, the new kinds in the save); the relay selftest
against `wrangler dev` (97 checks); two `fake_neighbour.mjs` towns swapping a livestock parcel, a seeds
parcel and their seed lists through it. **Not tested:** anything in a running game (the window's layout,
animals leaving and arriving, a trading post's spawn, waiting and the retry, a return, a save and load
with animals waiting); macOS and Linux builds.
