// ============================================================================
// src/ext/free_camera/free_camera.cpp -- NOT RETAIL. The fork's camera (always on)
// ============================================================================
// docs/fork/FREE_CAMERA.md; the contract is free_camera.h, the curve free_camera_math.h.
// ============================================================================
#include "ext/free_camera/free_camera.h"
#include "ext/free_camera/free_camera_math.h"

#include <cmath>
#include <cstdio>

#include "ext/registry.h"                  // Ext::Ext(), Ext::GateProfileForced()
#include "ext/eye_camera/eye_camera.h"     // its follow wins over this camera
#include "Entity/ComponentEntity.h"         // InternalPtr<ComponentEntity>::Get() needs the class complete
#include "Game/GameUpdateLoop.h"
#include "Game/Map.h"
#include "Game/PlayerController.h"
#include "Game/PlayerToolManager.h"
#include "graphics/Camera.h"
#include "Game/inputbindings.h"   // GameKey
#include "input/Input.h"

namespace Ext {
namespace FreeCamera {

namespace {

// The camera's own state (see free_camera.h: the saved fields get it clamped into retail's ranges).
struct State {
    bool valid = false;
    const PlayerController* pc = nullptr;   // the game it belongs to (a new game starts again)
    float zoom = 40.0f;      // the distance the wheel asks for
    float distance = 40.0f;  // smoothed toward `zoom`
    float tilt = 0.0f;       // the player's tilt off the curve
    float pitch = -45.0f;    // smoothed toward TargetPitch(distance, tilt)
    float focusZ = 0.0f;     // the ground height under the focus, smoothed
    bool focusValid = false;
    // What this camera last wrote into the saved fields: anything else there came from elsewhere.
    float wroteDistance = 0.0f;
    float wrotePitch = 0.0f;
    float wroteZoom = 0.0f;
};
State g;

// Retail's per-frame smoothing (camera_input.cpp kSmoothNew / kSmoothOld), so the feel matches retail's.
constexpr float kSmoothNew = 0.1f;
constexpr float kSmoothOld = 0.9f;
constexpr float kFocusSmooth = 0.2f;
constexpr float kDeg2Rad = 0.017453292f;

bool Differs(float a, float b) {
    return std::fabs(a - b) > 0.001f;
}

// The ground height at world (x, y): the map's heightmap (Map::GetTerrainPos 0x14009f3e0 with flag 0, the
// query the camera follow uses), the point held inside the map.
bool GroundAt(float x, float y, float& z) {
    if (GameUpdateLoop::_singleton == nullptr) return false;
    Map* map = GameUpdateLoop::_singleton->m_game;
    if (map == nullptr || map->size <= 2) return false;
    const float half = static_cast<float>(map->size) * 0.5f - 1.0f;
    const float in[3] = {Clamp(x, -half, half), Clamp(y, -half, half), 0.0f};
    float out[3] = {0.0f, 0.0f, 0.0f};
    map->GetTerrainPos(out, in, '\0', nullptr);
    if (!std::isfinite(out[2])) return false;
    z = out[2];
    return true;
}

// Take the state from the saved fields: a new game, a load, a camera view key or the pin harness wrote them.
void TakeFromFields(const PlayerToolManager& tools, const PlayerController& pc) {
    g.pc = &pc;
    g.distance = Clamp(pc.distance, kMinDistance, kMaxDistance);
    g.zoom = tools.zoomTarget > 0.0f ? Clamp(tools.zoomTarget, kMinDistance, kMaxDistance) : g.distance;
    g.pitch = Clamp(pc.pitch, kSteepestPitch, kFlattestPitch);
    g.tilt = Clamp(g.pitch - AutoPitch(g.distance), -kMaxTilt, kMaxTilt);
    g.focusValid = false;
    g.valid = true;
    std::fprintf(stderr, "[FreeCamera] from the saved camera: distance %.1f pitch %.1f (tilt %.1f)\n",
                 g.distance, g.pitch, g.tilt);
}

}  // namespace

bool On() {
    if (GameUpdateLoop::_singleton == nullptr || GameUpdateLoop::_singleton->m_playerController == nullptr)
        return false;
    if (GateProfileForced()) return false;
    if (Ext::Ext().eye_camera && EyeCamera::Active()) return false;
    return true;
}

float Update(PlayerToolManager& tools, PlayerController& pc, const Input::KeyMap& keys, int zoomDir, float heldZoom,
             float dt) {
    (void)dt;
    if (!g.valid || g.pc != &pc || Differs(pc.distance, g.wroteDistance) || Differs(pc.pitch, g.wrotePitch) ||
        Differs(tools.zoomTarget, g.wroteZoom)) {
        TakeFromFields(tools, pc);
    }

    // The wheel / zoom keys: one notch is one step along the curve.
    if (zoomDir != 0) g.zoom = ZoomStep(g.zoom, zoomDir > 0 ? 1 : -1);
    // ext.touch_mode's held zoom button or pinch: retail's units, one notch per retail step (5).
    if (heldZoom != 0.0f) g.zoom = HeldZoom(g.zoom, heldZoom);

    // The tilt: Pitch Up / Pitch Down (retail's PitchUp / PitchDown) and the middle mouse dragged up or down
    // (MouseMiddle held, its MouseDeltaY; its MouseDeltaX turns the yaw in retail's code).
    int keySteps = 0;
    if (keys.Pressed(0, ToUnderlying(GameKey::PitchUp))) keySteps = 1;
    else if (keys.Pressed(0, ToUnderlying(GameKey::PitchDown))) keySteps = -1;
    int dragY = 0;
    if (keys.GetValue(0, ToUnderlying(GameKey::MouseMiddle)))
        dragY = static_cast<short>(keys.GetValue(0, ToUnderlying(GameKey::MouseDeltaY)));
    g.tilt = StepTilt(g.tilt, keySteps, dragY);

    // Smooth toward the targets as retail does.
    g.distance = g.distance * kSmoothOld + g.zoom * kSmoothNew;
    const float targetPitch = TargetPitch(g.distance, g.tilt);
    g.pitch = targetPitch * kSmoothNew + g.pitch * kSmoothOld;

    // The focus height: the ground under the focus point.
    float ground = 0.0f;
    if (GroundAt(pc.target.x, pc.target.y, ground)) {
        g.focusZ = g.focusValid ? g.focusZ * (1.0f - kFocusSmooth) + ground * kFocusSmooth : ground;
        g.focusValid = true;
    }

    // The saved fields, clamped into retail's ranges.
    pc.distance = Clamp(g.distance, kRetailMinDistance, kRetailMaxDistance);
    pc.pitch = Clamp(g.pitch, kRetailSteepest, kRetailFlattest);
    tools.zoomTarget = Clamp(g.zoom, kRetailMinDistance, kRetailMaxDistance);
    tools.pitchTarget = Clamp(targetPitch, kRetailSteepest, kRetailFlattest);
    g.wroteDistance = pc.distance;
    g.wrotePitch = pc.pitch;
    g.wroteZoom = tools.zoomTarget;

    return PanSpeed(g.distance);
}

float Distance() {
    return g.valid ? g.distance : 40.0f;
}

void Apply(PlayerController& pc) {
    pc.CalcTransform();   // 0x1400983f0: the saved +0x00 transform, from the clamped fields
    if (!g.valid || g.pc != &pc) return;   // no Update yet: retail's own camera write stands this frame
    const float yawR = pc.yaw * kDeg2Rad;
    const float pitchR = g.pitch * kDeg2Rad;
    // Vector3::FromYawPitch's direction (0x1800220b0), exactly.
    const float dirX = -std::cos(pitchR) * std::sin(yawR);
    const float dirY = std::cos(pitchR) * std::cos(yawR);
    const float dirZ = std::sin(pitchR);
    const float focusZ = g.focusValid ? g.focusZ : pc.target.z;
    const Math::Vector3 focus(pc.target.x, pc.target.y, focusZ);
    Math::Vector3 eye(focus.x - dirX * g.distance, focus.y - dirY * g.distance, focus.z - dirZ * g.distance);
    float ground = 0.0f;
    if (GroundAt(eye.x, eye.y, ground)) eye.z = LiftEye(eye.z, ground);
    const Math::Transform t = Math::Transform::FromLookAt(eye, focus);
    pc.camera.SetCameraToWorld(t.AsTransform3());
}

float NearPlane() {
    return Ext::FreeCamera::NearPlane(Distance());
}

float FarPlane(float retailFar) {
    return Ext::FreeCamera::FarPlane(g.valid ? g.pitch : -45.0f, retailFar);
}

}  // namespace FreeCamera
}  // namespace Ext
