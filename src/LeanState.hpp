#pragma once

#include <atomic>
#include <cstdint>

namespace taczlean {

enum class LeanSide : std::uint8_t { Left = 0, Right = 1 };
enum class InputSource : std::uint8_t { Keybind = 1, HudButton = 2 };

class LeanState {
public:
    static LeanState& instance();

    void setEnabled(bool enabled) noexcept;
    bool enabled() const noexcept;
    void setInput(LeanSide side, InputSource source, bool down) noexcept;
    void clearInputs() noexcept;
    void setRotationDegrees(float degrees) noexcept;
    void setLateralBlocks(float blocks) noexcept;
    float rotationDegrees() const noexcept;
    float lateralBlocks() const noexcept;
    bool leftDown() const noexcept;
    bool rightDown() const noexcept;

private:
    LeanState() = default;
    static constexpr std::uint8_t sourceBit(InputSource source) noexcept {
        return static_cast<std::uint8_t>(source);
    }

    std::atomic<bool> m_enabled{true};
    std::atomic<std::uint8_t> m_leftSources{0};
    std::atomic<std::uint8_t> m_rightSources{0};
    std::atomic<float> m_rotationDegrees{17.0f};
    std::atomic<float> m_lateralBlocks{0.22f};
};

} // namespace taczlean
