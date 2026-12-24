#include "hooks/ResourcePackHooks.h"

#include "ll/api/memory/Hook.h"

#include <atomic>

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
#include "mc/client/game/MinecraftGame.h"
#include "mc/resources/ResourcePackManager.h"
#endif

namespace brpm::client_hooks {

namespace {

std::atomic<bool> gAllowInGameGlobalPacks{true};
std::atomic<bool> gHotReloadOnExit{true};
std::atomic<bool> gDebugLogging{false};
std::atomic<bool> gReloading{false};
ll::io::Logger*   gLogger = nullptr;

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS

std::atomic<MinecraftGame*>       gGame{nullptr};
std::atomic<ResourcePackManager*> gPackManager{nullptr};

LL_TYPE_INSTANCE_HOOK(
    ComposeFullStackHook,
    ll::memory::HookPriority::Normal,
    ResourcePackManager,
    &ResourcePackManager::_composeFullStack,
    void
) {
    gPackManager.store(this, std::memory_order_release);
    if (gDebugLogging.load() && gLogger) {
        gLogger->debug("[BRPM] ResourcePackManager::_composeFullStack");
    }
    origin();
}

LL_TYPE_INSTANCE_HOOK(
    ActivePacksChangedHook,
    ll::memory::HookPriority::Normal,
    MinecraftGame,
    &MinecraftGame::_onActiveResourcePacksChanged,
    void,
    ::ResourcePackManager& mgr,
    bool                   fullVanillaPackOnStack
) {
    gGame.store(this, std::memory_order_release);
    gPackManager.store(&mgr, std::memory_order_release);
    if (gDebugLogging.load() && gLogger) {
        gLogger->debug("[BRPM] _onActiveResourcePacksChanged (fullVanilla={})", fullVanillaPackOnStack);
    }
    origin(mgr, fullVanillaPackOnStack);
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
    logger.info("Installed BetterResourcePackManager 26.60.14 hooks.");
#else
    logger.info("Core mod active (built without --enable_game_hooks=y).");
#endif
}

void uninstallHooks() {
#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
    ActivePacksChangedHook::unhook();
    ComposeFullStackHook::unhook();
    gGame.store(nullptr, std::memory_order_release);
    gPackManager.store(nullptr, std::memory_order_release);
#endif
    gLogger = nullptr;
}

void requestInGamePackReload(IClientInstance& /*client*/) {
#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
    auto* game = gGame.load(std::memory_order_acquire);
    auto* mgr  = gPackManager.load(std::memory_order_acquire);
    if (!game || !mgr) {
        if (gLogger) {
            gLogger->warn("Reload skipped: MinecraftGame or ResourcePackManager not captured yet.");
        }
        return;
    }
    if (gReloading.exchange(true)) {
        return;
    }
    if (gLogger) {
        gLogger->info("Reloading active resource packs...");
    }
    game->$onActiveResourcePacksChanged(*mgr);
    gReloading.store(false);
#else
    if (gLogger) {
        gLogger->info("Reload hotkey pressed (enable --enable_game_hooks=y to reload packs).");
    }
#endif
}

} // namespace brpm::client_hooks
