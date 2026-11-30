#pragma once
// ============================================================================
// src/ext/free_camera/free_camera_math.h -- NOT RETAIL. The fork's camera: the pure part
// ============================================================================
// docs/fork/FREE_CAMERA.md. Pure functions of the zoom distance and the player's tilt, unit tested
// (tests/unit/ext_free_camera_test.cpp); free_camera.cpp applies them to the game's camera.
//
// The shape, as in Anno: the mouse wheel moves the camera along one curve. Far out it looks steeply
// down on the town; zooming in brings it down toward the ground and flattens the view, until close in it
// looks along the ground at the horizon. The player can tilt the view off that curve (middle-mouse drag
// up / down, or the Pitch Up / Pitch Down keys), and the tilt stays as they zoom.
//
// Distances are world units (one map tile = 1). Pitch is in degrees as PlayerController keeps it:
// negative looks down, -90 straight down, 0 along the ground.
// ============================================================================

#include <cmath>
#include <cstdlib>

namespace Ext {
namespace FreeCamera {

// The zoom range. Retail's is 20 .. 130 (camera_input.cpp kZoomMin / kZoomMax).
constexpr float kMinDistance = 1.5f;
constexpr float kMaxDistance = 200.0f;
// One wheel notch or zoom key press multiplies the distance by this (in) or its inverse (out), so every
// notch feels the same near and far. Retail adds or takes 5 units a notch.
constexpr float kZoomInFactor = 0.85f;

// The curve: the pitch at the nearest zoom and at the farthest, and how it bends between (see AutoPitch).
constexpr float kNearPitch = -4.0f;
constexpr float kFarPitch = -68.0f;
constexpr float kCurveExponent = 0.8f;

// The player's tilt off the curve, degrees either way (positive flattens the view).
constexpr float kMaxTilt = 50.0f;
constexpr float kTiltPerKey = 6.0f;          // Pitch Up / Pitch Down
constexpr float kTiltPerPixel = 0.25f;       // middle-mouse drag, vertical

// The pitch never passes these: -85 is retail's own steepest (Vector3::FromYawPitch and FromLookAt
// turn the view over near straight down); -1 keeps the eye looking a little down.
constexpr float kSteepestPitch = -85.0f;
constexpr float kFlattestPitch = -1.0f;

// The eye stays at least this high over the ground under it.
constexpr float kEyeClearance = 0.7f;

// The near and far clip planes. Retail draws with 2 .. 512 (GameUpdateLoop::Draw step 4). Close in, a
// near plane of 2 cuts the buildings in front of the eye away, so it shrinks with the distance (down to
// ext.eye_camera's 0.1); a flat view sees farther, so the far plane grows as the view flattens.
constexpr float kRetailNear = 2.0f;
constexpr float kMinNear = 0.1f;
constexpr float kNearPerDistance = 0.05f;
constexpr float kFlatFar = 900.0f;

// Retail's ranges for the fields a save keeps (PlayerController's pitch and distance, the tool manager's
// zoom and pitch targets). This camera writes only values inside them, so a save stays a retail save.
constexpr float kRetailMinDistance = 20.0f;
constexpr float kRetailMaxDistance = 130.0f;
constexpr float kRetailSteepest = -85.0f;
constexpr float kRetailFlattest = -25.0f;

inline float Clamp(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// Where the distance is on the zoom range: 0 nearest, 1 farthest, on a log scale (each notch is one step).
inline float ZoomFraction(float distance) {
    const float t = std::log(distance / kMinDistance) / std::log(kMaxDistance / kMinDistance);
    return Clamp(t, 0.0f, 1.0f);
}

// The curve's pitch at a distance: kNearPitch nearest, kFarPitch farthest. The exponent below 1 makes it
// steepen quickly as the camera rises off the ground and level off far out (about -42 at retail's
// nearest, 20; about -63 at retail's farthest, 130; about -27 at 6; about -11 at 2).
inline float AutoPitch(float distance) {
    const float t = ZoomFraction(distance);
    return kNearPitch + (kFarPitch - kNearPitch) * std::pow(t, kCurveExponent);
}

// The pitch the camera turns to: the curve plus the player's tilt, kept inside the limits.
inline float TargetPitch(float distance, float tilt) {
    return Clamp(AutoPitch(distance) + tilt, kSteepestPitch, kFlattestPitch);
}

// The distance after `notches` zoom steps (positive in, as retail's zoomDir).
inline float ZoomStep(float distance, int notches) {
    const float f = notches > 0 ? kZoomInFactor : 1.0f / kZoomInFactor;
    for (int n = std::abs(notches); n > 0; --n) distance *= f;
    return Clamp(distance, kMinDistance, kMaxDistance);
}

// The distance after a continuous zoom of `retailUnits` (ext.touch_mode's held zoom, + in): retail's step
// of 5 units counts as one notch, in fractions.
inline float HeldZoom(float distance, float retailUnits) {
    distance *= std::pow(kZoomInFactor, retailUnits / 5.0f);
    return Clamp(distance, kMinDistance, kMaxDistance);
}

// The tilt after the inputs of one frame: key presses (+1 up = flatter, -1 down) and the middle-mouse
// drag's vertical pixels, the game's MouseDeltaY (key map id 3), which is positive for a move UP the screen
// (seen in game, 2026-11-29). So dragging down flattens the view toward the horizon, as if pulling the
// ground toward you, and dragging up looks further down.
inline float StepTilt(float tilt, int keySteps, int dragPixelsY) {
    tilt += static_cast<float>(keySteps) * kTiltPerKey;
    tilt -= static_cast<float>(dragPixelsY) * kTiltPerPixel;
    return Clamp(tilt, -kMaxTilt, kMaxTilt);
}

// Pan speed (units a second) at a distance: retail's line through its own two points (12 at 20, 70 at
// 130: camera_input.cpp kPanSpeedNear / kPanSpeedFar), so it is retail's speed inside retail's range,
// and carried on beyond it.
inline float PanSpeed(float distance) {
    const float slope = (70.0f - 12.0f) / (130.0f - 20.0f);
    return Clamp(12.0f + (distance - 20.0f) * slope, 1.5f, 110.0f);
}

inline float NearPlane(float distance) {
    return Clamp(distance * kNearPerDistance, kMinNear, kRetailNear);
}

// The far plane: the frame's own (`frameFar`: retail's 512, or ext.better_camera's past the terrain's
// diagonal) looking down (-45 and steeper), growing toward kFlatFar along the ground; never nearer than the
// frame's own.
inline float FarPlane(float pitch, float frameFar) {
    if (frameFar >= kFlatFar) return frameFar;
    const float flat = Clamp((pitch + 45.0f) / 44.0f, 0.0f, 1.0f);   // 0 at -45, 1 at -1
    return frameFar + (kFlatFar - frameFar) * flat;
}

// The eye height after the clearance rule: never below the ground under it plus kEyeClearance.
inline float LiftEye(float eyeZ, float groundZ) {
    const float floor = groundZ + kEyeClearance;
    return eyeZ < floor ? floor : eyeZ;
}

}  // namespace FreeCamera
}  // namespace Ext
