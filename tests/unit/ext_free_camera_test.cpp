// ============================================================================
// tests/unit/ext_free_camera_test.cpp -- the fork's camera, its pure part
// ============================================================================
// src/ext/free_camera/free_camera_math.h without the game: the zoom curve (flat near the ground, steep far
// out, always inside the pitch limits), the zoom steps and their limits, the player's tilt, the pan speed
// (retail's inside retail's range), the clip planes and the eye's clearance over the ground.
// ============================================================================
#include "unit.h"
#include "ext/free_camera/free_camera_math.h"

#include <cmath>

namespace FC = Ext::FreeCamera;

UNIT_TEST(ext_free_camera_curve_is_flat_near_and_steep_far) {
    CHECK(std::fabs(FC::AutoPitch(FC::kMinDistance) - FC::kNearPitch) < 1e-4f);
    CHECK(std::fabs(FC::AutoPitch(FC::kMaxDistance) - FC::kFarPitch) < 1e-4f);
    // Monotonic: every step out looks further down.
    float last = FC::AutoPitch(FC::kMinDistance);
    for (float d = FC::kMinDistance; d <= FC::kMaxDistance; d *= 1.05f) {
        const float p = FC::AutoPitch(d);
        CHECK(p <= last + 1e-5f);
        last = p;
    }
    // Inside retail's range it is a retail-like view; near the ground it is close to level.
    CHECK(FC::AutoPitch(20.0f) < -35.0f && FC::AutoPitch(20.0f) > -50.0f);
    CHECK(FC::AutoPitch(2.0f) > -15.0f);
}

UNIT_TEST(ext_free_camera_pitch_stays_inside_its_limits) {
    for (float d = 0.5f; d <= 400.0f; d *= 1.1f) {
        for (int tilt = -60; tilt <= 60; tilt += 5) {
            const float p = FC::TargetPitch(d, static_cast<float>(tilt));
            CHECK(p >= FC::kSteepestPitch && p <= FC::kFlattestPitch);
        }
    }
}

UNIT_TEST(ext_free_camera_zoom_steps_are_even_and_bounded) {
    float d = 40.0f;
    const float in1 = FC::ZoomStep(d, 1);
    CHECK(std::fabs(in1 - 40.0f * FC::kZoomInFactor) < 1e-4f);
    CHECK(std::fabs(FC::ZoomStep(in1, -1) - 40.0f) < 1e-3f);          // out undoes in
    for (int i = 0; i < 200; ++i) d = FC::ZoomStep(d, 1);
    CHECK(d == FC::kMinDistance);
    for (int i = 0; i < 200; ++i) d = FC::ZoomStep(d, -1);
    CHECK(d == FC::kMaxDistance);
    CHECK(FC::ZoomStep(40.0f, 0) == 40.0f);
}

UNIT_TEST(ext_free_camera_tilt) {
    CHECK(FC::StepTilt(0.0f, 1, 0) == FC::kTiltPerKey);                // Pitch Up flattens
    CHECK(FC::StepTilt(0.0f, -1, 0) == -FC::kTiltPerKey);
    CHECK(FC::StepTilt(0.0f, 0, 8) < 0.0f);                            // MouseDeltaY > 0 (dragging up) looks further down
    CHECK(FC::StepTilt(0.0f, 0, -8) > 0.0f);                           // dragging down flattens
    CHECK(FC::StepTilt(0.0f, 0, 100000) == -FC::kMaxTilt);
    CHECK(FC::StepTilt(0.0f, 0, -100000) == FC::kMaxTilt);
}

UNIT_TEST(ext_free_camera_pan_speed_is_retails_in_retails_range) {
    CHECK(std::fabs(FC::PanSpeed(20.0f) - 12.0f) < 1e-4f);
    CHECK(std::fabs(FC::PanSpeed(130.0f) - 70.0f) < 1e-3f);
    CHECK(FC::PanSpeed(FC::kMinDistance) >= 1.5f);
    CHECK(FC::PanSpeed(FC::kMaxDistance) > 70.0f);
}

UNIT_TEST(ext_free_camera_clip_planes_and_clearance) {
    CHECK(FC::NearPlane(100.0f) == FC::kRetailNear);                    // far out: retail's 2
    CHECK(FC::NearPlane(FC::kMinDistance) < 0.2f);                      // close in: small
    CHECK(FC::FarPlane(-70.0f, 512.0f) == 512.0f);                      // looking down: retail's far plane
    CHECK(FC::FarPlane(-1.0f, 512.0f) == FC::kFlatFar);                 // along the ground: farther
    CHECK(FC::LiftEye(5.0f, 1.0f) == 5.0f);
    CHECK(std::fabs(FC::LiftEye(1.0f, 1.0f) - (1.0f + FC::kEyeClearance)) < 1e-6f);
}

UNIT_TEST(ext_free_camera_held_zoom_and_far_plane_floor) {
    CHECK(std::fabs(FC::HeldZoom(40.0f, 5.0f) - 40.0f * FC::kZoomInFactor) < 1e-3f);   // one retail step = one notch
    CHECK(std::fabs(FC::HeldZoom(FC::HeldZoom(40.0f, 2.5f), -2.5f) - 40.0f) < 1e-3f);
    CHECK(FC::HeldZoom(2.0f, 1000.0f) == FC::kMinDistance);
    CHECK(FC::FarPlane(-1.0f, 2000.0f) == 2000.0f);                     // better_camera's far plane is kept
    CHECK(FC::FarPlane(-70.0f, 2000.0f) == 2000.0f);
}
