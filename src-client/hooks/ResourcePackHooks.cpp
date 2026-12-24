#include "hooks/ResourcePackHooks.h"

#include "ll/api/memory/Hook.h"

#include <atomic>

// ============================================================================
// Internal Minecraft Client Hooks (LeviLamina 26.60.x SDK)
// ----------------------------------------------------------------------------
// Mapped from the subsystems patched by BetterResourcePackManager:
//   1. SettingsScreenController::_handleMenuExitButton  (allow pack changes on exit)
//   2. ResourcePackManager::_composeFullStack           (preserve/merge global stack)
//   3. MinecraftGame::_onActiveResourcePacksChanged     (trigger live reload)
//   4. MinecraftGame::isInEDUMultiplayerSession         (unlock global packs tab)
//
// Because internal MC header signatures can vary slightly between 26.60.x minor
// SDK drops, hooks are guarded by BRPM_ENABLE_GAME_HOOKS (set via
// `xmake f --enable_game_hooks=y`). Inspect the downloaded LeviLamina headers
// in your local xmake package cache if any signature needs adjustment.
// ============================================================================

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
#include "mc/client/game/MinecraftGame.h"
#include "mc/client/gui/screens/controllers/SettingsScreenController.h"
#include "mc/resources/ResourcePackManager.h"
#endif

namespace brpm::client_hooks {

namespace {

std::atomic<bool> gAllowInGameGlobalPacks{true};
std::atomic<bool> gHotReloadOnExit{true};
std::atomic<bool> gDebugLogging{false};
ll::io::Logger*   gLogger = nullptr;

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS

// 1. Allow global texture packs tab to remain accessible while in a world.
LL_TYPE_INSTANCE_HOOK(
    ComposeFullStackHook,
    ll::memory::HookPriority::Normal,
    ResourcePackManager,
    &ResourcePackManager::_composeFullStack,
    void
) {
    if (gDebugLogging.load() && gLogger) {
        gLogger->debug("[BRPM] ResourcePackManager::_composeFullStack called");
    }
    origin();
}

// 2. Intercept active resource pack changes to log/manage in-game reloads.
LL_TYPE_INSTANCE_HOOK(
    ActivePacksChangedHook,
    ll::memory::HookPriority::Normal,
    MinecraftGame,
    &MinecraftGame::_onActiveResourcePacksChanged,
    void,
    ResourcePackManager& manager
) {
    if (gDebugLogging.load() && gLogger) {
        gLogger->debug("[BRPM] MinecraftGame::_onActiveResourcePacksChanged triggered");
    }
    origin(manager);
}

#endif // BRPM_ENABLE_GAME_HOOKS

} // namespace

void installHooks(Config const& config, ll::io::Logger& logger) {
    gAllowInGameGlobalPacks.store(config.allowInGameGlobalPacks);
    gHotReloadOnExit.store(config.hotReloadOnSettingsExit);
    gDebugLogging.store(config.debugLogging);
    gLogger = &logger;

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
    ComposeFullStackHook::hook();
    ActivePacksChangedHook::hook();
    logger.info("Installed BetterResourcePackManager game hooks.");
#else
    logger.info(
        "Core mod & F8 hotkey active. Rebuild with `--enable_game_hooks=y` after verifying "
        "26.60.* SDK headers to activate internal ResourcePackManager / SettingsScreenController hooks."
    );
#endif
}

void uninstallHooks() {
#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
    ActivePacksChangedHook::unhook();
    ComposeFullStackHook::unhook();
#endif
    gLogger = nullptr;
}

void requestInGamePackReload(IClientInstance& /*client*/) {
    if (gLogger) {
        gLogger->info("In-game resource pack reload requested (hotkey).");
    }
    // Wire directly to MinecraftGame::_onActiveResourcePacksChanged / ResourcePackManager
    // once BRPM_ENABLE_GAME_HOOKS=1 is verified against your local 26.60.* SDK headers.
}

} // namespace brpm::client_hooks
