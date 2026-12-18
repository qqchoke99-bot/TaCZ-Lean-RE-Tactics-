#include "CameraHook.hpp"
#include "LeanState.hpp"
#include "Version.hpp"

#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

#include <atomic>
#include <cstdlib>
#include <string>
#include <string_view>

namespace {
using namespace taczlean;
constexpr std::string_view kModuleId = "taczlean.re_tactics";
constexpr std::string_view kModId = "taczlean-re-tactics";
std::atomic<bool> g_moduleEnabled{true};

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

void onKeybind(std::string_view, std::string_view key, bool isDown) {
    const bool down = isDown && g_moduleEnabled.load(std::memory_order_acquire);
    if (key == "leanLeft")
        setSideInput(LeanSide::Left, InputSource::Keybind, down);
    else if (key == "leanRight")
        setSideInput(LeanSide::Right, InputSource::Keybind, down);
}

void onConfigChanged(std::string_view, std::string_view key, std::string_view value) {
    std::string owned(value);
    char* end = nullptr;
    const float number = std::strtof(owned.c_str(), &end);
    if (end == owned.c_str() || *end != '\0') return;

    auto& state = LeanState::instance();
    if (key == "leanAngle") state.setRotationDegrees(number);
    else if (key == "lateralOffset") state.setLateralBlocks(number);
}

void onModuleToggle(std::string_view, bool enabled) {
    g_moduleEnabled.store(enabled, std::memory_order_release);
    LeanState::instance().setEnabled(enabled);
}

bool registerControls(pl::mod::ModContext& context) {
    using namespace pl::modmenu;
    ModuleBuilder module(std::string(kModuleId), "TaCZ: Lean (RE-Tactics)");
    module.modId(std::string(kModId))
        .description("Hold Q/E or the on-screen buttons to lean. Adjust the camera roll and side offset below.")
        .defaultEnabled(true)
        .onToggle(onModuleToggle)
        .onConfigChanged(onConfigChanged)
        .onKeybind(onKeybind)
        .config("leanLeft", "Lean Left key", ConfigType::Keybind, "Q")
        .config("leanRight", "Lean Right key", ConfigType::Keybind, "E")
        .config("leanAngle", "Lean rotation", ConfigType::SliderFloat, "17", "0", "45")
        .config("lateralOffset", "Camera side offset (blocks)", ConfigType::SliderFloat, "0.22", "0", "0.60");

    if (!module.registerModule()) {
        context.logger().error("TaCZ Lean: failed to register the Mod Menu controls");
        return false;
    }

    const bool left = ButtonBuilder("taczlean.left", "Lean Left")
        .moduleId(std::string(kModuleId)).modId(std::string(kModId)).label("Q")
        .androidKeyCode(0).behavior(ButtonBehavior::Hold).defaultVisible(true)
        .onEvent(leftButton).registerButton();
    const bool right = ButtonBuilder("taczlean.right", "Lean Right")
        .moduleId(std::string(kModuleId)).modId(std::string(kModId)).label("E")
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
        return registerControls(context);
    }

    bool enable(pl::mod::ModContext& context) {
        if (!installCameraHook(context)) return false;
        g_moduleEnabled.store(true, std::memory_order_release);
        LeanState::instance().setEnabled(true);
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
