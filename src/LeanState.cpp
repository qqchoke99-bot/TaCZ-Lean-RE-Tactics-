#include "LeanState.hpp"
#include "taczlean/LeanMath.hpp"

namespace taczlean {

LeanState& LeanState::instance() {
    static LeanState state;
    return state;
}

void LeanState::setEnabled(bool enabled) noexcept {
    m_enabled.store(enabled, std::memory_order_release);
    if (!enabled) clearInputs();
}

bool LeanState::enabled() const noexcept {
    return m_enabled.load(std::memory_order_acquire);
}

void LeanState::setInput(LeanSide side, InputSource source, bool down) noexcept {
    auto& bits = side == LeanSide::Left ? m_leftSources : m_rightSources;
    const auto bit = sourceBit(source);
    if (down) bits.fetch_or(bit, std::memory_order_acq_rel);
    else bits.fetch_and(static_cast<std::uint8_t>(~bit), std::memory_order_acq_rel);
}

void LeanState::clearInputs() noexcept {
    m_leftSources.store(0, std::memory_order_release);
    m_rightSources.store(0, std::memory_order_release);
}

void LeanState::setRotationDegrees(float degrees) noexcept {
    m_rotationDegrees.store(clampFinite(degrees, 0.0f, 45.0f), std::memory_order_release);
}

void LeanState::setLateralBlocks(float blocks) noexcept {
    m_lateralBlocks.store(clampFinite(blocks, 0.0f, 0.60f), std::memory_order_release);
}

float LeanState::rotationDegrees() const noexcept {
    return m_rotationDegrees.load(std::memory_order_acquire);
}

float LeanState::lateralBlocks() const noexcept {
    return m_lateralBlocks.load(std::memory_order_acquire);
}

bool LeanState::leftDown() const noexcept {
    return m_enabled.load(std::memory_order_acquire) &&
           m_leftSources.load(std::memory_order_acquire) != 0;
}

bool LeanState::rightDown() const noexcept {
    return m_enabled.load(std::memory_order_acquire) &&
           m_rightSources.load(std::memory_order_acquire) != 0;
}

} // namespace taczlean
