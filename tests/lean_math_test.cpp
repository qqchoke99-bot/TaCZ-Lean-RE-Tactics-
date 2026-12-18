#include "LeanState.hpp"
#include "taczlean/LeanMath.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

namespace {
bool near(float a, float b, float epsilon = 1.0e-4f) {
    return std::fabs(a - b) <= epsilon;
}
}

int main() {
    using namespace taczlean;

    const auto left = targetFor(true, false, 17.0f, 0.22f);
    const auto right = targetFor(false, true, 17.0f, 0.22f);
    const auto neutral = targetFor(true, true, 17.0f, 0.22f);
    assert(near(left.rollDegrees, 17.0f) && near(left.lateralBlocks, -0.22f));
    assert(near(right.rollDegrees, -17.0f) && near(right.lateralBlocks, 0.22f));
    assert(near(neutral.rollDegrees, 0.0f) && near(neutral.lateralBlocks, 0.0f));
    assert(near(targetFor(true, false, 99.0f, 9.0f).rollDegrees, 45.0f));
    assert(near(targetFor(true, false, NAN, NAN).rollDegrees, 0.0f));

    LeanPose current{};
    current = smoothToward(current, left, 1.0f / 60.0f);
    assert(near(current.rollDegrees, 4.25f));
    assert(near(current.lateralBlocks, -0.055f));
    const auto released = smoothToward(current, {}, 1.0f / 60.0f);
    assert(std::fabs(released.rollDegrees) < std::fabs(current.rollDegrees));
    assert(std::fabs(released.lateralBlocks) < std::fabs(current.lateralBlocks));

    const ViewMatrix identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    ViewMatrix shifted{};
    assert(applyLeanToView(identity, {0.0f, 0.22f}, shifted));
    assert(near(shifted[12], -0.22f));
    assert(near(shifted[0], 1.0f) && near(shifted[5], 1.0f));

    ViewMatrix rolled{};
    assert(applyLeanToView(identity, {17.0f, 0.0f}, rolled));
    assert(!near(rolled[1], identity[1]) || !near(rolled[4], identity[4]));
    const float col0 = rolled[0] * rolled[0] + rolled[1] * rolled[1] + rolled[2] * rolled[2];
    const float col1 = rolled[4] * rolled[4] + rolled[5] * rolled[5] + rolled[6] * rolled[6];
    const float dot = rolled[0] * rolled[4] + rolled[1] * rolled[5] + rolled[2] * rolled[6];
    assert(near(col0, 1.0f) && near(col1, 1.0f) && near(dot, 0.0f));

    ViewMatrix unchanged{};
    auto invalid = identity;
    invalid[0] = NAN;
    assert(!applyLeanToView(invalid, {17.0f, 0.2f}, unchanged));
    assert(!applyLeanToView(identity, {INFINITY, 0.2f}, unchanged));

    auto& state = LeanState::instance();
    state.setEnabled(true);
    state.clearInputs();
    state.setInput(LeanSide::Left, InputSource::Keybind, true);
    state.setInput(LeanSide::Left, InputSource::HudButton, true);
    state.setInput(LeanSide::Left, InputSource::HudButton, false);
    assert(state.leftDown()); // releasing one source must not cancel the other
    state.setInput(LeanSide::Left, InputSource::Keybind, false);
    assert(!state.leftDown());
    state.setInput(LeanSide::Right, InputSource::HudButton, true);
    state.setEnabled(false);
    assert(!state.rightDown());
    state.setEnabled(true);

    std::cout << "lean math/state tests passed\n";
}
