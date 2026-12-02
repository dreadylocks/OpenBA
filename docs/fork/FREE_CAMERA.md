# The camera (this fork)

Zoom in much closer, tilt the view down to the horizon, and a mouse wheel that zooms and tilts together,
as in Anno. Code: `src/ext/free_camera/`. Asked for by the user on 2026-11-29.

## 1. Rulings (the user, 2026-11-29)

- **Always on**, like the fork's other features: no Extensions row. The gate's command-line faithful
  profile (`/profile:faithful`) keeps retail's camera, so the gate's runs stay retail's. ext.eye_camera,
  while it follows a citizen, has the camera as before.

## 2. Using it

| Input | What happens |
|---|---|
| mouse wheel, zoom keys | moves the camera along one curve: far out it looks steeply down, zooming in lowers it toward the ground and flattens the view, and close in it looks along the ground |
| middle mouse, drag left / right | turns the view (retail's) |
| middle mouse, drag up / down | tilts the view off the curve: dragging down flattens it toward the horizon (pulling the ground toward you), up looks further down |
| Pitch Up / Pitch Down keys | the same tilt, a step a press |
| WASD, arrows, screen edges | pan (retail's), faster far out and slower close in |

The tilt stays as you zoom. The zoom runs from 1.5 to 200 units (retail's: 20 to 130), each wheel notch
the same 15% step near and far (retail's: 5 units).

## 3. How it works

- **The curve** (`free_camera_math.h`, unit tested in `tests/unit/ext_free_camera_test.cpp`): the pitch is
  -4 degrees at the nearest zoom and -68 at the farthest, on a log scale of the distance bent by an
  exponent of 0.8. That is about -42 at retail's nearest zoom (20), -63 at retail's farthest (130), -27 at
  6 and -11 at 2. The player's tilt adds up to 50 degrees either way; the result stays between -85
  (retail's own steepest) and -1.
- **The focus** sits on the ground under the camera's target (Map::GetTerrainPos), not at height 0 as
  retail's does: close in, the camera turns about the ground the player is looking at. The eye stays at
  least 0.7 over the ground under it.
- **The clip planes**: the near plane shrinks with the distance (retail's 2 cut the buildings in front of a
  close eye away; down to 0.1, ext.eye_camera's), and the far plane grows from retail's 512 to 900 as the
  view flattens toward the horizon.
- **Saves stay retail saves.** The camera keeps its zoom, tilt, pitch and focus height to itself. The fields
  a save keeps (PlayerController's pitch, distance and transform, the tool manager's zoom and pitch
  targets) get its values clamped into retail's ranges every frame, and the saved transform is still
  retail's CalcTransform of them. Retail's pitch blend turns the view over for a zoom target outside 20 to
  130 (`docs/extensions/handins/BETTERCAM.md`), so nothing outside reaches a save. When anything else
  writes those fields (a load, a camera view key, the BANISHED_CAMERA_PIN harness), the camera takes its
  state from them again ("[FreeCamera] from the saved camera ..." in standalone_error.log).
- **The seams** (each picks the fork's camera with `FreeCamera::On()`): `PlayerToolManager::UpdateCamera`
  (zoom, pitch and distance), `GameUpdateLoop::Update` step 6 (the camera transform),
  `GameUpdateLoop::Draw` step 4 (the clip planes), and the two one-shot camera writes in
  `toolbardialog.cpp`: `OpenPauseMenu` (step 6 does not run while the menu pauses the game, so the paused
  view would otherwise be retail's clamped one) and `CenterOnEntity`.
- Retail's zoom and pitch block, which this camera replaces, carries ext.better_camera's zoom range,
  ext.camera_angle's and ext.camera_tilt's pitch: those do nothing to the zoom and pitch while this camera
  is on. Two of ext.better_camera's still apply: its far plane past the terrain's diagonal (the far plane
  is never nearer than it) and its pan clamp, which reads a distance past 130 as 130. ext.touch_mode's held
  zoom button and pinch move this camera's zoom, retail's step of 5 units counting as one notch.

## 4. Not done

- Camera views (the five saved views, retail's keys) store and give back retail's clamped fields, so a view
  saved close in comes back at 20 units.
- Tested (Windows, debug build, 2026-11-29): unit tests (6), and a game loaded from a neighbour-town save
  (single player). The camera took the save's view ("from the saved camera: distance 20.0 pitch -25.0");
  12 wheel notches in brought it down among the bamboo looking along the ground at the hills; all the way
  out it looked down on the town through retail's fog; a middle-mouse drag down levelled the view at a
  house's porch with the horizon behind it, with no clipping at the near plane. Not yet seen: the view over
  water, the pause menu's background, a camera view key, and Linux or the Mac.
