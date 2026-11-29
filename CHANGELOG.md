# Changelog

One section per release, newest first. The section of the version being tagged is the GitHub
release's notes (`.github/workflows/release.yml` reads it with `tools/release/changelog_section.py`).
Headings are `## vX.Y.Z (YYYY-MM-DD)`; the version is the CMake `VERSION` in `CMakeLists.txt`.

## v1.2.0 (2026-11-29)

OpenBA updates itself from now on, and the neighbor's town looks as its owner sees it.

**Updates**
- This is the first release that updates itself. Install it by hand once, from a zip below as before.
  After that the game looks for a new release when it starts and every two hours while it runs,
  downloads it in the background and installs it the next time you start the game. While one is
  ready, a **Restart to update** button on the main menu and the pause menu installs it at once (in a
  game it saves first, then loads your town back).
- A download is installed only if it carries this fork's signature. A new build that fails to start is
  put back to the one before it, and one that crashed isn't offered again.
- Turn it off with **Update automatically** in the Extensions dialog. How it works:
  `docs/fork/AUTO_UPDATE.md`.

**Neighbor towns**
- Your neighbor's stockpiles show the piles their owner sees. This needs the relay from this release
  (`tools/neighbour_server`); an older relay passes everything else and leaves them empty.
- Your neighbor's livestock shows, in its pastures or roaming, as their villagers already did.
- Bridges and walkways built of several pieces (the docks mod's among them) show whole; before, only
  one piece of each reached the neighbor.
- A building that's placed but still waiting for its materials shows only its ground, as on its owner's
  map; before, it showed the first stage of its foundation.

**Building**
- Remove Roads takes up a finished road again: a laborer comes and clears each tile. Before, the order
  cancelled itself and the road stayed.

**Known issues**
- A pasture or pen that isn't built yet draws nothing on its owner's map.
- A connection that dies without closing can show your neighbor as still there until it reconnects.
- If `RKEditorChoiceEdition.pkm` is incomplete on disk, loading a save asks whether to load an "out of
  date" mod. The file is cut short; download the mod again.
- The Windows exe isn't code-signed, so Windows may warn about the zip downloaded in a browser. Updates
  the game downloads itself don't get that warning.

## v1.1.2 (2026-11-27)

Neighbor towns that stay in step, a copy and move tool, and crash reports.

**Neighbor towns**
- Most of what follows needs the relay from this release (`tools/neighbour_server`, `npx wrangler deploy`).
  Against an older relay the towns still connect and play, but they don't restate themselves, compare
  their nature or get the newer replay when you come back.
- The two towns keep the same map. On every join and once a minute, each town restates what it has
  (its buildings and their stages, its finished roads, its land), and the relay corrects the other
  side. A line that goes quiet is dropped after about a minute and joined again.
- Leaving and coming back no longer brings back trees felled or roads taken up after your last save,
  or keeps buildings and land the neighbor gave up while you were away.
- Nature stays the same in both copies. Each town grows the trees and plants on its own half of the
  map and sends them to the other, the two copies compare themselves every 45 seconds and mend any
  difference, and plants no longer die early on a shared map.
- Roads of every kind reach the neighbor (no Colonial Charter road ever did), and you can't take up
  the neighbor's road. Two towns placing on the same land at once no longer both get a building.
- Villagers keep moving smoothly when a lot is being shared; the event log shows every event (every
  other one was hidden); chat sends only on Enter or Send.

**Building**
- Copy and paste buildings, roads, fields, pastures, orchards and stockpiles, and move buildings and
  roads: the new toolbar button (two houses), or Ctrl+C, Ctrl+X and Ctrl+V. A move is instant and keeps
  a building's workers, residents and goods. Fields, pastures, orchards, stockpiles and unfinished sites
  can be copied but not moved yet. How it works: `docs/fork/COPY_MOVE.md`.
- A road you lay shows at once, even while paused (before, it appeared only when another road tile
  finished somewhere).
- The cost label of a road or field you drag sits beside the cursor at any UI scale (it drifted on a
  Retina Mac).

**Crash reports**
- After a crash, the next start keeps that run's logs in a `crash_reports` folder beside the logs
  (before, starting again emptied the crash log).
- Those logs are then sent in the background to a crash report address, with your user name taken out
  of file paths: this fork's Sentry project for the downloads below, or your own Sentry DSN in
  `settings.cfg` as `crashreport.dsn`. Turn it off with **Send crash reports** in the Extensions
  dialog. How it works and what is sent: `docs/fork/CRASH_REPORTS.md`.
- Seen to arrive from the Mac. Windows and Linux send the same report but haven't been checked yet.

**Known issues**
- Remove Roads doesn't take up a finished road.
- A pasture or pen that isn't built yet draws nothing on its owner's map.
- A connection that dies without closing can show your neighbor as still there until it reconnects.
- If `RKEditorChoiceEdition.pkm` is incomplete on disk, loading a save asks whether to load an "out of
  date" mod. The file is cut short; download the mod again.

## v1.1.1 (2026-10-24)

Fixes from the second neighbor towns game.

**Neighbor towns**
- You now see the ground under your neighbor's buildings: stockpile yards, field soil, orchards,
  pastures and foundations. Stockpiles, which have no building on them, showed nothing before.
- Changing the game speed changes it for both of you, like pausing.
- Loading an older save no longer leaves your neighbor seeing buildings you no longer have: the
  relay forgets what your town held and your game sends it all again.
- Roads finished after loading a save always say which road they are.
- The relay needs updating for these (`tools/neighbour_server`, `npx wrangler deploy`); older games
  still work with it.

## v1.1.0 (2026-10-24)

This fork's first release (dreadylocks/OpenBA): **neighbor towns**, a two-player mode where each of
you builds your own town on one shared map, each on your own computer, talking through a small relay.
Ordinary single-player games are unchanged: the mode is an extension, off unless you start a game from
the Multiplayer screen.

**Neighbor towns**
- **Multiplayer** on the main menu: a searchable list of rooms, New room (one land, or Continents:
  experimental), Join room with a password, your own rooms marked "yours" (Load saved game, or Start
  over). The relay you connect to is remembered.
- The same map on every machine: Windows, macOS and Linux build identical land from a room's seed.
- You see each other's buildings (see-through), roads and felled or planted trees, and each other's
  villagers walking about. Pausing pauses both games.
- Chat, send goods and send a family to your neighbor (press N in game).
- Your seat in a room is kept, so you can come back to your town; changes made while the relay was
  unreachable are saved and sent on the next connect.
- Both players need the same Banished data and the same mods (or none); a room that needs a mod's map
  size does not show in the list yet.
- Relay: `tools/neighbour_server` (a Cloudflare Worker); you can run your own. How to play:
  `docs/fork/MAC_VS_PC.md`; how it works: `docs/fork/NEIGHBOUR_TOWNS.md`, `docs/fork/NEIGHBOUR_PROTOCOL.md`.

**Platforms**
- Linux can join neighbor towns (a WebSocket client on OpenSSL); the Linux package now needs
  OpenSSL 3 (`libssl.so.3`), which current distributions ship.
- macOS: trackpad tap-to-click works, and Macs reach the relay (it had refused their connection).

**Fixes**
- Demolishing a building in a neighbor game no longer crashes it.

**Known**
- Continents maps are experimental and look wrong in places (mountainous coasts, cut-off lakes).
- Villagers of your neighbor are drawn about a second late; a town of more than ~300 shows its first ~300.
- The packages are not code-signed yet: Windows asks before running it ("More info", "Run anyway").

## v1.0.1 (2026-10-23)

Second release of OpenBA, five days after v1.0.0: Linux and macOS packages for the first time,
mod loading an order of magnitude faster, the first contributed fixes and extensions, and the
release build itself now made by GitHub Actions.

**Platforms and packages**
- Linux x86-64 package (`OpenBA-v1.0.1-linux-x64.tar.gz`): the exe with SDL3 and dxvk-native 3.1.1
  beside it, a launcher script and a README. Unpack next to the game's `WinData` folder and run `OpenBA.sh`.
- macOS Apple-silicon package (`OpenBA-v1.0.1-mac-arm64.zip`): an app bundle with a Metal renderer and a
  DirectX-to-Metal shader converter, Retina-aware UI (LucaSammartino, PRs #5, #6, #7).
- Windows x64 zip unchanged in layout (`OpenBA-v1.0.1.zip`: `OpenBA.exe`, the FrancophilSans files, README, licences).
- Every package is built by the Release workflow from the tag; CI builds and runs the unit tests on
  Windows, Linux and macOS and the no-doors acceptance check on every pull request. `main` is PR-only.

**Loading and memory (issue #13, MegaMod)**
- Main menu with the MegaMod loaded: about 60 s down to 14 s; memory 13.5 GB down to 2.5 GB.
- Exact, faster package reading: bulk array reads and memcpy LZ decode, packed reads served from a
  read-only mapping of the package, a hash index beside the resource tree and the package directory,
  package remount and mod sort done once and reused.
- The loading screen shows during the boot's loader frames and names the mod being loaded
  (`ext.load_progress`); the loader loops return at once and draw while the loader works.
- New class A extensions, on by default unless noted: `ext.decode_ahead` (next compressed blocks decode
  on worker threads), `ext.async_gpu_create` (GPU buffers and textures created on worker threads),
  `ext.create_on_demand` (GPU objects created at first use, their bytes skipped at load),
  `ext.share_gpu_data` (equal immutable buffers and textures share one GPU object), `ext.compress_ao`
  (baked AO maps as BC4), `ext.package_cache` and `ext.stream_cache` (the merged package directory and
  the consumed part of each resource stream kept in an on-disk derived cache for the next start).
- An on-disk derived-data cache of load-time transforms of the user's own data (never shipped), with
  its size and a Clear cache button on the Enhanced tab.
- `fix.large_packages`: mod packages larger than 2 GiB load (64-bit offsets).
- Present runs outside the device lock, under a backend Present mutex.

**Fixes**
- `fix.terrain_resort`: the red squares. Flat ground no longer stays marked too steep after flattening,
  and a cleared tree, ore or goods pile leaves steep ground buildable. Reproduced from the saves Karl sent in;
  thanks to him for the report.
- Garbled screen after minimize / restore or a fullscreen toggle (kralyerg, PR #17).
- The Town Hall Inventory tab counted every building as a home (kralyerg, PR #15).
- `fix.rock_seat`: rocks and iron ore are drawn seated on the slope instead of floating (render only).
- Decals over a rebuilt terrain chunk are re-meshed with it (retail `RebuildDirtyChunks`).
- The resource-limit UI accepts any ledger index a row's config names, not only 0..10 (#10).

**Extensions**
- `ext.restricted_foods` (class C, kralyerg, PR #11): choose which foods citizens eat. The first class C
  extension; it brings the shared extension toolbar window, a save-state codec, and host records in the
  save tail so a B / C extension's window and state survive a reload.
- `ext.high_limits` (kralyerg, PR #9): limit boxes take up to 999,999,999.
- `ext.no_fog` (kralyerg, PR #14): remove the fog from the picture (off by default).
- `ext.better_camera`: zoom range 1..200 and a steady tilt (class B, off by default).
- `ext.draw_batch` and `ext.terrain_batch` (class A, on): merged decal, road, smoke and terrain draw runs,
  a CPU saver for weak CPUs; the render-pipe fence is released before Present.
- Exact performance work with no behaviour change: start-town scatter Perlin precomputed in parallel
  rows, sound-effect buffers decoded in parallel at load, an ambient-environment scan memo.

**Project**
- The extension standard (`docs/extensions/DESIGN.md` §3): ids, directories, `Ext::<Id>` namespaces,
  hosts, codec, seams, hand-ins and tests on one form; every extension moved onto it.
- Platform and renderer seams: `Platform::` hooks, `BANISHED_RENDER_BACKEND` with a `backend.cmake` per
  renderer, backend-neutral code in `src/render/common/`.
- The main menu's build line shows the git commit and build date beside the version (README "Versioning").
- `AGENTS.md` (the contributor rule sheet), `CONTRIBUTING.md`, `THIRD_PARTY_NOTICES.md`, `.clang-format`.
- The FrancophilSans typeface files are kept unchanged in `tools/release/fonts/` with their notice, so a
  release is built from the repository alone.
- `-ffp-contract=off` everywhere, for identical float results across compilers and ARM.

Thanks to kralyerg and LucaSammartino for their pull requests.

## v1.0.0 (2026-10-18)

First release of OpenBA, the work of eight months (February to October 2026). Matching functionality
to retail Banished 1.0.7 with more performant and extendable code: the main exe, the runtime and the
DX11 video module are all ported and contained in `src/`. Extensions add features such as ambient
occlusion, foliage shadowing and performance tweaks. Windows x64 only; the Linux build was in its
foundational stages.
