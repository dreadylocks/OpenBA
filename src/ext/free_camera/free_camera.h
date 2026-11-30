#pragma once
// ============================================================================
// src/ext/free_camera/free_camera.h -- NOT RETAIL. The fork's camera (always on)
// ============================================================================
// docs/fork/FREE_CAMERA.md. Asked for by the user on 2026-11-29: zoom in much closer, tilt down to the
// horizon, and an Anno-style mouse wheel that zooms and tilts together. The curve and its limits are
// free_camera_math.h.
//
// ALWAYS ON (the user's ruling for fork features, and for this one, 2026-11-29): no Extensions row. Two
// things hand the camera back to retail's: the gate's command-line faithful profile
// (Ext::GateProfileForced, so the gate's runs stay retail's), and ext.eye_camera while it follows a
// citizen (its own camera wins).
//
// SAVES stay retail saves. The camera keeps its own zoom, tilt, pitch and focus height here; the fields a
// save keeps (PlayerController's pitch / distance / transform, the tool manager's zoom and pitch targets)
// get this camera's values clamped into retail's own ranges every frame. Retail reading a save made here
// sees a camera it could have made itself (its pitch blend flips the view for a zoom target outside
// 20 .. 130: BETTERCAM.md). When something else writes those fields (a load, a camera view key, the
// BANISHED_CAMERA_PIN harness), the camera takes its state from them again.
//
// THE SEAMS (each selected at the caller with On()):
//   PlayerToolManager::UpdateCamera   zoom, pitch and distance: Update() instead of retail's block
//   GameUpdateLoop::Update step 6     the camera transform: Apply() instead of CalcTransform's
//   GameUpdateLoop::Draw step 4       the frustum: NearPlane() / FarPlane() instead of 2 / 512
// ============================================================================

class PlayerController;    // Game/PlayerController.h
class PlayerToolManager;   // Game/PlayerToolManager.h
namespace Input { class KeyMap; }

namespace Ext {
namespace FreeCamera {

// True when this camera drives the game's: a game is running, not under the gate's faithful profile, and
// ext.eye_camera is not following a citizen.
bool On();

// PlayerToolManager::UpdateCamera's zoom / pitch / distance block. `zoomDir` is retail's (the zoom keys,
// else the wheel, already zeroed while a dialog has the mouse); `heldZoom` is ext.touch_mode's continuous
// zoom in retail's units (+ in, 0 without touch). Returns the pan speed for the frame.
float Update(PlayerToolManager& tools, PlayerController& pc, const Input::KeyMap& keys, int zoomDir, float heldZoom,
             float dt);

// The distance the camera is at (for the map-bounds clamp of the focus).
float Distance();

// GameUpdateLoop::Update step 6: retail's CalcTransform for the saved +0x00 transform (from the clamped
// fields), then this camera's own transform on the camera.
void Apply(PlayerController& pc);

// GameUpdateLoop::Draw step 4's planes.
float NearPlane();
float FarPlane(float retailFar);

}  // namespace FreeCamera
}  // namespace Ext
