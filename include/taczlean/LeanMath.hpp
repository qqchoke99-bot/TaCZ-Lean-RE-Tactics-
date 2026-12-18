#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace taczlean {

using ViewMatrix = std::array<float, 16>;

struct LeanTarget {
    float rollDegrees{};
    float lateralBlocks{};
};

struct LeanPose {
    float rollDegrees{};
    float lateralBlocks{};
};

inline float clampFinite(float value, float low, float high, float fallback = 0.0f) {
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

// Match the existing Levi prototype's controls: Q leans left; E leans right.
// A single configured angle and offset are mirrored to the opposite direction.
inline LeanTarget targetFor(bool left, bool right, float angleDegrees,
                            float lateralBlocks) {
    const float angle = clampFinite(angleDegrees, 0.0f, 45.0f);
    const float offset = clampFinite(lateralBlocks, 0.0f, 0.60f);
    if (left == right) return {};
    if (left) return {angle, -offset};
    return {-angle, offset};
}

// Exponential smoothing equivalent to a 0.25 lerp at 60 FPS, but stable when
// the camera callback frame time varies. dt is capped to avoid a giant snap
// after a pause or app resume.
inline LeanPose smoothToward(LeanPose current, LeanTarget target, float dtSeconds) {
    const float dt = clampFinite(dtSeconds, 0.0f, 0.10f);
    constexpr float kPerFrameRetention = 0.75f;
    constexpr float kReferenceFrameSeconds = 1.0f / 60.0f;
    const float alpha = 1.0f - std::pow(kPerFrameRetention, dt / kReferenceFrameSeconds);
    return {
        current.rollDegrees + (target.rollDegrees - current.rollDegrees) * alpha,
        current.lateralBlocks + (target.lateralBlocks - current.lateralBlocks) * alpha,
    };
}

struct Quaternion {
    float x{}, y{}, z{}, w{1.0f};
};

inline Quaternion multiply(Quaternion a, Quaternion b) {
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
    };
}

// Compose a camera-local lateral translation and roll into a column-major view
// matrix. This follows the matrix/quaternion convention in the supplied AL
// camera SDK. It intentionally edits only the per-frame view matrix returned
// by the guarded camera API; it does not write player rotation or entity state.
inline bool applyLeanToView(const ViewMatrix& input, LeanPose lean, ViewMatrix& output) {
    if (!std::isfinite(lean.rollDegrees) || !std::isfinite(lean.lateralBlocks)) return false;
    for (float value : input) {
        if (!std::isfinite(value)) return false;
    }

    output = input;
    output[12] -= lean.lateralBlocks;

    constexpr float degreesToRadians = 0.01745329251994329577f;
    const float halfRoll = std::remainder(lean.rollDegrees, 360.0f) * degreesToRadians * 0.5f;
    Quaternion q{0.0f, 0.0f, std::sin(halfRoll), std::cos(halfRoll)};
    // A view matrix is the inverse camera transform.
    q.x = -q.x;
    q.y = -q.y;
    q.z = -q.z;

    for (unsigned column = 0; column < 4; ++column) {
        const unsigned index = column * 4;
        const float vx = output[index];
        const float vy = output[index + 1];
        const float vz = output[index + 2];
        const float tx = 2.0f * (q.y * vz - q.z * vy);
        const float ty = 2.0f * (q.z * vx - q.x * vz);
        const float tz = 2.0f * (q.x * vy - q.y * vx);
        output[index] = vx + q.w * tx + q.y * tz - q.z * ty;
        output[index + 1] = vy + q.w * ty + q.z * tx - q.x * tz;
        output[index + 2] = vz + q.w * tz + q.x * ty - q.y * tx;
    }

    for (float value : output) {
        if (!std::isfinite(value)) return false;
    }
    return true;
}

} // namespace taczlean
