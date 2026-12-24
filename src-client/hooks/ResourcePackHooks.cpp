#include "hooks/ResourcePackHooks.h"

#include "ll/api/memory/Hook.h"
#include "mod/ModLogger.h"

#include <atomic>
#include <exception>
#include <optional>
#include <string>

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
#include "mc/client/game/MinecraftGame.h"
#include "mc/resources/ResourcePackManager.h"
#endif

#include "mc/client/game/IClientInstance.h"
#include "mc/client/gui/GuiData.h"

namespace brpm::client_hooks {

namespace {

std::atomic<bool> gAllowInGameGlobalPacks{true};
std::atomic<bool> gHotReloadOnExit{true};
std::atomic<bool> gShowIndicator{true};
std::atomic<bool> gDebugLogging{false};
std::atomic<bool> gReloading{false};
std::atomic<bool> gLastFullVanilla{true};

void showInGameMessage(IClientInstance& client, std::string const& message) {
    if (!gShowIndicator.load()) {
        return;
    }
    try {
        auto gui = client.getGuiData();
        gui->displayClientMessage(message, std::nullopt, false);
    } catch (std::exception const& e) {
        ModLogger::getInstance().error(std::string("showInGameMessage() failed: ") + e.what());
    } catch (...) {
        ModLogger::getInstance().error("showInGameMessage() failed with unknown exception.");
    }
}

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
    if (gDebugLogging.load()) {
        ModLogger::getInstance().info("[Hook] ResourcePackManager::_composeFullStack");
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
    gLastFullVanilla.store(fullVanillaPackOnStack, std::memory_order_release);
    if (gDebugLogging.load()) {
        ModLogger::getInstance().info(
            std::string("[Hook] _onActiveResourcePacksChanged (fullVanilla=") +
            (fullVanillaPackOnStack ? "true" : "false") + ")"
        );
    }
    origin(mgr, fullVanillaPackOnStack);
}

#endif // BRPM_ENABLE_GAME_HOOKS

} // namespace

void installHooks(Config const& config) {
    gAllowInGameGlobalPacks.store(config.allowInGameGlobalPacks);
    gHotReloadOnExit.store(config.hotReloadOnSettingsExit);
    gShowIndicator.store(config.showInGameIndicator);
    gDebugLogging.store(config.debugLogging);

    auto& log = ModLogger::getInstance();
#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
    try {
        ComposeFullStackHook::hook();
        ActivePacksChangedHook::hook();
        log.info("Installed BetterResourcePackManager 26.60.14 hooks.");
    } catch (std::exception const& e) {
        log.error(std::string("Failed to install hooks: ") + e.what());
    } catch (...) {
        log.error("Failed to install hooks: unknown exception.");
    }
#else
    log.warn("Built without --enable_game_hooks=y; game hooks disabled.");
#endif
}

void uninstallHooks() {
#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
    ActivePacksChangedHook::unhook();
    ComposeFullStackHook::unhook();
    gGame.store(nullptr, std::memory_order_release);
    gPackManager.store(nullptr, std::memory_order_release);
#endif
    ModLogger::getInstance().info("Uninstalled hooks.");
}

void requestInGamePackReload(IClientInstance& client) {
    auto& log = ModLogger::getInstance();

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
    auto* game = gGame.load(std::memory_order_acquire);
    auto* mgr  = gPackManager.load(std::memory_order_acquire);
    if (!game || !mgr) {
        log.warn("Reload skipped: MinecraftGame or ResourcePackManager pointer not captured yet.");
        showInGameMessage(client, "§e[BRPM] Loaded v0.1.1 — waiting for pack manager (change a pack once or re-enter world).");
        return;
    }
    if (gReloading.exchange(true)) {
        log.warn("Reload already in progress; ignoring duplicate trigger.");
        return;
    }
    try {
        log.info("Reloading active resource packs...");
        showInGameMessage(client, "§a[BRPM] Loaded v0.1.1 — Reloading resource packs...");
        game->_onActiveResourcePacksChanged(*mgr, gLastFullVanilla.load(std::memory_order_acquire));
        log.info("Resource pack reload completed.");
    } catch (std::exception const& e) {
        std::string err = std::string("Reload failed: ") + e.what();
        log.error(err);
        showInGameMessage(client, "§c[BRPM] " + err);
    } catch (...) {
        log.error("Reload failed with unknown exception.");
        showInGameMessage(client, "§c[BRPM] Reload failed (see logs/brpm.log).");
    }
    gReloading.store(false);
#else
    log.info("Hotkey pressed (game hooks disabled in this build).");
    showInGameMessage(client, "§a[BRPM] Mod loaded v0.1.1 (hooks disabled in build).");
#endif
}

void triggerReloadDirect() {
    auto& log = ModLogger::getInstance();

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
    auto* game = gGame.load(std::memory_order_acquire);
    auto* mgr  = gPackManager.load(std::memory_order_acquire);
    if (!game || !mgr) {
        log.warn("Reload skipped (direct): MinecraftGame or ResourcePackManager pointer not captured yet.");
        return;
    }
    if (gReloading.exchange(true)) {
        log.warn("Reload already in progress; ignoring duplicate trigger.");
        return;
    }
    try {
        log.info("Reloading active resource packs (direct KeyInputEvent)...");
        game->_onActiveResourcePacksChanged(*mgr, gLastFullVanilla.load(std::memory_order_acquire));
        log.info("Resource pack reload completed (direct).");
    } catch (std::exception const& e) {
        log.error(std::string("Reload failed (direct): ") + e.what());
    } catch (...) {
        log.error("Reload failed (direct) with unknown exception.");
    }
    gReloading.store(false);
#else
    log.info("Hotkey pressed (direct, game hooks disabled in this build).");
#endif
}

} // namespace brpm::client_hooks
