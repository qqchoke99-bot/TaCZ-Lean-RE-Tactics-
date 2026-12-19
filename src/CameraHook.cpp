#include "CameraHook.hpp"

#include "LeanState.hpp"
#include "taczlean/LeanMath.hpp"

#include <pl/Logger.hpp>
#include <pl/memory/Hook.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <link.h>
#include <string>
#include <thread>

namespace taczlean {
namespace {

// These are RVAs and entry fingerprints from the user's 1.26.62.1 camera SDK.
// Runtime checks below refuse to install if any expected code has changed.
constexpr std::uintptr_t kCameraSetup = 0x0b7cf9e8;
constexpr std::uintptr_t kViewMatrix = 0x11a19cc8;
constexpr std::uintptr_t kRefreshCamera = 0x11a1c67c;
constexpr std::uintptr_t kLocalPlayerGetter = 0x09b7f6d0;
constexpr std::uintptr_t kIsThirdPerson = 0x09b8dbe0;
constexpr std::uintptr_t kClientVtable = 0x138904b0;
constexpr std::uintptr_t kRendererClientOffset = 0x10f8;
constexpr std::uintptr_t kRendererViewCacheOffset = 0x0eb0;

constexpr std::array<std::uint8_t, 32> kCameraSetupGuard{
    0xff,0x03,0x04,0xd1,0xee,0x3b,0x00,0xfd,0xed,0x33,0x08,0x6d,0xeb,0x2b,0x09,0x6d,
    0xe9,0x23,0x0a,0x6d,0xfd,0x7b,0x0b,0xa9,0xfa,0x67,0x0c,0xa9,0xf8,0x5f,0x0d,0xa9};
constexpr std::array<std::uint8_t, 32> kViewMatrixGuard{
    0x0a,0x24,0x42,0xa9,0xe8,0x03,0x00,0xaa,0x0b,0x04,0x40,0xf9,0x29,0x01,0x0a,0x8b,
    0x29,0x05,0x00,0xd1,0x2a,0xfd,0x43,0xd3,0x29,0x15,0x40,0x92,0x4a,0xe5,0x7d,0x92};
constexpr std::array<std::uint8_t, 32> kRefreshCameraGuard{
    0xff,0x43,0x05,0xd1,0xfd,0x7b,0x11,0xa9,0xfc,0x93,0x00,0xf9,0xf6,0x57,0x13,0xa9,
    0xf4,0x4f,0x14,0xa9,0xfd,0x43,0x04,0x91,0x55,0xd0,0x3b,0xd5,0xf3,0x03,0x00,0xaa};
constexpr std::array<std::uint8_t, 32> kLocalPlayerGuard{
    0xff,0x43,0x01,0xd1,0xfd,0x7b,0x03,0xa9,0xf3,0x23,0x00,0xf9,0xfd,0xc3,0x00,0x91,
    0x53,0xd0,0x3b,0xd5,0xe8,0x03,0x00,0xaa,0xe0,0x23,0x00,0x91,0x69,0x16,0x40,0xf9};
constexpr std::array<std::uint8_t, 32> kPerspectiveGuard{
    0xff,0xc3,0x01,0xd1,0xfd,0x7b,0x04,0xa9,0xf5,0x2b,0x00,0xf9,0xf4,0x4f,0x06,0xa9,
    0xfd,0x03,0x01,0x91,0x55,0xd0,0x3b,0xd5,0xa8,0x16,0x40,0xf9,0xa8,0x83,0x1f,0xf8};

std::uintptr_t g_base{};
void* g_originalSetup{};
std::atomic<bool> g_installed{false};

using SetupFn = void (*)(void*, void*, float);
using MatrixFn = float* (*)(void*);
using RefreshFn = void (*)(void*);
using LocalPlayerFn = void* (*)(void*);

int findMinecraftBase(dl_phdr_info* info, std::size_t, void* out) {
    if (info && info->dlpi_name && std::strstr(info->dlpi_name, "libminecraftpe.so")) {
        *static_cast<std::uintptr_t*>(out) = static_cast<std::uintptr_t>(info->dlpi_addr);
        return 1;
    }
    return 0;
}

template <std::size_t N>
bool matches(std::uintptr_t address, const std::array<std::uint8_t, N>& bytes) {
    return address != 0 &&
           std::memcmp(reinterpret_cast<const void*>(address), bytes.data(), bytes.size()) == 0;
}

std::string hexBytes(const std::uint8_t* bytes, std::size_t size) {
    constexpr char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(size * 2);
    for (std::size_t i = 0; i < size; ++i) {
        out.push_back(digits[bytes[i] >> 4]);
        out.push_back(digits[bytes[i] & 0x0f]);
    }
    return out;
}

template <std::size_t N>
bool verifyGuard(pl::mod::ModContext& context, const char* name, const char* rvaText,
                 std::uintptr_t address, const std::array<std::uint8_t, N>& expected) {
    if (matches(address, expected)) return true;
    const auto* actual = reinterpret_cast<const std::uint8_t*>(address);
    context.logger().error(
        "TaCZ Lean: runtime fingerprint mismatch in {} at RVA {} (expected {}, actual {})",
        name, rvaText, hexBytes(expected.data(), expected.size()),
        hexBytes(actual, expected.size()));
    return false;
}

bool verifyTargetBuild(pl::mod::ModContext& context) {
    if (!g_base) {
        context.logger().error(
            "TaCZ Lean: libminecraftpe.so was not found by dl_iterate_phdr");
        return false;
    }

    bool valid = true;
    valid = verifyGuard(context, "camera setup", "0x0b7cf9e8",
                        g_base + kCameraSetup, kCameraSetupGuard) && valid;
    valid = verifyGuard(context, "view matrix", "0x11a19cc8",
                        g_base + kViewMatrix, kViewMatrixGuard) && valid;
    valid = verifyGuard(context, "camera refresh", "0x11a1c67c",
                        g_base + kRefreshCamera, kRefreshCameraGuard) && valid;
    valid = verifyGuard(context, "local-player getter", "0x09b7f6d0",
                        g_base + kLocalPlayerGetter, kLocalPlayerGuard) && valid;
    valid = verifyGuard(context, "perspective check", "0x09b8dbe0",
                        g_base + kIsThirdPerson, kPerspectiveGuard) && valid;
    if (valid) context.logger().info("TaCZ Lean: all five runtime camera fingerprints matched");
    return valid;
}

bool isLocalPlayerRenderer(void* renderer) {
    if (!renderer) return false;
    void* client = nullptr;
    std::memcpy(&client, static_cast<const std::uint8_t*>(renderer) + kRendererClientOffset,
                sizeof(client));
    if (!client) return false;

    std::uintptr_t vtable = 0;
    std::memcpy(&vtable, client, sizeof(vtable));
    if (vtable != g_base + kClientVtable) return false;

    const auto getLocalPlayer = reinterpret_cast<LocalPlayerFn>(g_base + kLocalPlayerGetter);
    // Apply to the local player's camera in either perspective. The feature
    // remains camera-only; it does not write third-person body/model bones.
    return getLocalPlayer(client) != nullptr;
}

void cameraSetupHook(void* renderer, void* camera, float partialTick) {
    const auto original = reinterpret_cast<SetupFn>(g_originalSetup);
    if (original) original(renderer, camera, partialTick);

    struct FrameState {
        LeanPose current{};
        std::chrono::steady_clock::time_point last{};
    };
    thread_local FrameState frame;
    auto& state = LeanState::instance();
    if (!g_installed.load(std::memory_order_acquire) || !state.enabled() ||
        !renderer || !camera || !isLocalPlayerRenderer(renderer)) {
        frame = {};
        return;
    }

    const bool left = state.leftDown();
    const bool right = state.rightDown();
    const auto target = targetFor(left, right, state.rotationDegrees(), state.lateralBlocks());
    const auto now = std::chrono::steady_clock::now();
    float dt = 1.0f / 60.0f;
    if (frame.last.time_since_epoch().count() != 0) {
        dt = std::chrono::duration<float>(now - frame.last).count();
    }
    frame.last = now;
    frame.current = smoothToward(frame.current, target, dt);

    if (std::fabs(frame.current.rollDegrees) < 0.001f &&
        std::fabs(frame.current.lateralBlocks) < 0.00001f) {
        frame.current = {};
        return;
    }

    const auto getViewMatrix = reinterpret_cast<MatrixFn>(g_base + kViewMatrix);
    const auto refresh = reinterpret_cast<RefreshFn>(g_base + kRefreshCamera);
    float* view = getViewMatrix(camera);
    if (!view) return;

    ViewMatrix source{};
    ViewMatrix adjusted{};
    std::memcpy(source.data(), view, sizeof(source));
    if (!applyLeanToView(source, frame.current, adjusted)) return;

    std::memcpy(view, adjusted.data(), sizeof(adjusted));
    auto* rendererCache = reinterpret_cast<float*>(
        static_cast<std::uint8_t*>(renderer) + kRendererViewCacheOffset);
    if (rendererCache != view)
        std::memcpy(rendererCache, adjusted.data(), sizeof(adjusted));
    refresh(camera);
}

} // namespace

bool installCameraHook(pl::mod::ModContext& context) {
    if (g_installed.load(std::memory_order_acquire)) return true;

    for (unsigned attempt = 0; attempt < 50 && !g_base; ++attempt) {
        dl_iterate_phdr(findMinecraftBase, &g_base);
        if (!g_base) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    if (!verifyTargetBuild(context)) {
        context.logger().error("TaCZ Lean: camera hook refused; see the fingerprint diagnostics above");
        return false;
    }

    const int result = pl::memory::hook(
        reinterpret_cast<void*>(g_base + kCameraSetup),
        reinterpret_cast<void*>(&cameraSetupHook), &g_originalSetup,
        pl::memory::HookPriority::Normal);
    if (result != 0 || !g_originalSetup) {
        context.logger().error("TaCZ Lean: camera setup hook installation failed");
        return false;
    }

    g_installed.store(true, std::memory_order_release);
    context.logger().info("TaCZ Lean: guarded 1.26.62.1 local-camera hook installed");
    return true;
}

bool cameraHookInstalled() noexcept {
    return g_installed.load(std::memory_order_acquire);
}

} // namespace taczlean
