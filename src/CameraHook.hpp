#pragma once

#include <pl/Mod.hpp>

namespace taczlean {

// Installs a fail-closed hook for the exact 1.26.62.1 libminecraftpe.so build.
// Once installed the hook remains as a passive trampoline when the mod is off;
// the preloader must not unload code that is still referenced by that hook.
bool installCameraHook(pl::mod::ModContext& context);
bool cameraHookInstalled() noexcept;

} // namespace taczlean
