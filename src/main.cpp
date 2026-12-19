#include "CameraHook.hpp"
#include "LeanState.hpp"
#include "Version.hpp"

#include <pl/Input.hpp>
#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

#include <array>
#include <atomic>
#include <cstdlib>
#include <string>
#include <string_view>

namespace {
using namespace taczlean;
constexpr std::string_view kModuleId = "taczlean.re_tactics";
constexpr std::array<int, 12> kLeanKeyCodes{
    0, 45, 33, 46, 34, 54, 52, 31, 50, 35, 36, 48};
constexpr std::string_view kLeanKeyChoices = "None,Q,E,R,F,Z,X,C,V,G,H,T";
std::atomic<bool> g_moduleEnabled{true};
std::atomic<bool> g_keyCallbackRegistered{false};
std::atomic<int> g_leftKeyCode{45};
std::atomic<int> g_rightKeyCode{33};

void setSideInput(LeanSide side, InputSource source, bool down) {
    LeanState::instance().setInput(side, source, down);
}

void leftButton(std::string_view, pl::modmenu::ButtonEvent event, float) {
    if (event == pl::modmenu::ButtonEvent::Down || event == pl::modmenu::ButtonEvent::Up)
        setSideInput(LeanSide::Left, InputSource::HudButton,
                     event == pl::modmenu::ButtonEvent::Down && g_moduleEnabled.load(std::memory_order_acquire));
}

void rightButton(std::string_view, pl::modmenu::ButtonEvent event, float) {
    if (event == pl::modmenu::ButtonEvent::Down || event == pl::modmenu::ButtonEvent::Up)
        setSideInput(LeanSide::Right, InputSource::HudButton,
                     event == pl::modmenu::ButtonEvent::Down && g_moduleEnabled.load(std::memory_order_acquire));
}

bool onGameKey(const pl::input::KeyEvent& event) {
    if (!g_moduleEnabled.load(std::memory_order_acquire)) return false;

    bool matched = false;
    if (event.keyCode == g_leftKeyCode.load(std::memory_order_acquire) && event.keyCode != 0) {
        setSideInput(LeanSide::Left, InputSource::Keybind, event.isKeyDown);
        matched = true;
    }
    if (event.keyCode == g_rightKeyCode.load(std::memory_order_acquire) && event.keyCode != 0) {
        setSideInput(LeanSide::Right, InputSource::Keybind, event.isKeyDown);
        matched = true;
    }
    return matched;
}

void onConfigChanged(std::string_view, std::string_view key, std::string_view value) {
    std::string owned(value);
    char* end = nullptr;
    const float number = std::strtof(owned.c_str(), &end);
    if (end == owned.c_str() || *end != '\0') return;

    auto& state = LeanState::instance();
    if (key == "leanLeftKey" || key == "leanRightKey") {
        const auto choice = static_cast<int>(number);
        if (number != static_cast<float>(choice) || choice < 0 ||
            static_cast<std::size_t>(choice) >= kLeanKeyCodes.size()) return;
        const int keyCode = kLeanKeyCodes[static_cast<std::size_t>(choice)];
        if (key == "leanLeftKey") {
            g_leftKeyCode.store(keyCode, std::memory_order_release);
            state.setInput(LeanSide::Left, InputSource::Keybind, false);
        } else {
            g_rightKeyCode.store(keyCode, std::memory_order_release);
            state.setInput(LeanSide::Right, InputSource::Keybind, false);
        }
    } else if (key == "leanAngle") state.setRotationDegrees(number);
    else if (key == "lateralOffset") state.setLateralBlocks(number);
}

void onModuleToggle(std::string_view, bool enabled) {
    g_moduleEnabled.store(enabled, std::memory_order_release);
    LeanState::instance().setEnabled(enabled);
}

bool registerControls(pl::mod::ModContext& context) {
    using namespace pl::modmenu;
    ModuleBuilder module(std::string(kModuleId), "TaCZ: Lean (RE-Tactics)");
    module.description("Hold your selected keyboard keys or on-screen buttons to lean. Choose keys from the list below.")
        .defaultEnabled(true)
        .onToggle(onModuleToggle)
        .onConfigChanged(onConfigChanged)
        // Radio choices are touch-editable; indices map to Android key codes above.
        .config("leanLeftKey", "Lean Left key", ConfigType::Radio, "1", std::string(kLeanKeyChoices))
        .config("leanRightKey", "Lean Right key", ConfigType::Radio, "2", std::string(kLeanKeyChoices))
        .config("leanAngle", "Lean rotation", ConfigType::SliderFloat, "17", "0", "45")
        .config("lateralOffset", "Camera side offset (blocks)", ConfigType::SliderFloat, "0.22", "0", "0.60");

    if (!module.registerModule()) {
        context.logger().error("TaCZ Lean: failed to register the Mod Menu controls");
        return false;
    }

    const bool left = ButtonBuilder("taczlean.left", "Lean Left")
        .moduleId(std::string(kModuleId)).label("L")
        .androidKeyCode(0).behavior(ButtonBehavior::Hold).defaultVisible(true)
        .onEvent(leftButton).registerButton();
    const bool right = ButtonBuilder("taczlean.right", "Lean Right")
        .moduleId(std::string(kModuleId)).label("R")
        .androidKeyCode(0).behavior(ButtonBehavior::Hold).defaultVisible(true)
        .onEvent(rightButton).registerButton();

    if (!left) context.logger().warn("TaCZ Lean: left HUD hold button unavailable; use the configured keybind");
    if (!right) context.logger().warn("TaCZ Lean: right HUD hold button unavailable; use the configured keybind");
    return true;
}

void unregisterControls() {
    pl::modmenu::unregisterButton("taczlean.left");
    pl::modmenu::unregisterButton("taczlean.right");
    pl::modmenu::unregisterModule(kModuleId);
}

class LeanMod {
public:
    bool load(pl::mod::ModContext& context) {
        LeanState::instance().setEnabled(g_moduleEnabled.load(std::memory_order_acquire));
        if (!registerControls(context)) return false;
        context.logger().info("TaCZ Lean v0.1.1 loaded; touch-selectable key controls are active");
        return true;
    }

    bool enable(pl::mod::ModContext& context) {
        if (!installCameraHook(context)) return false;
        g_moduleEnabled.store(true, std::memory_order_release);
        LeanState::instance().setEnabled(true);
        if (!g_keyCallbackRegistered.exchange(true, std::memory_order_acq_rel))
            pl::input::registerKeyCallback(onGameKey);
        return true;
    }

    bool disable(pl::mod::ModContext&) {
        g_moduleEnabled.store(false, std::memory_order_release);
        LeanState::instance().setEnabled(false);
        return true;
    }

    bool unload(pl::mod::ModContext&) {
        LeanState::instance().setEnabled(false);
        // The camera hook points into this shared library. Keep the module
        // resident rather than unmapping code while the engine can call it.
        if (cameraHookInstalled()) return false;
        unregisterControls();
        return true;
    }
};

LeanMod g_mod;
} // namespace

PL_REGISTER_MOD(LeanMod, g_mod)
