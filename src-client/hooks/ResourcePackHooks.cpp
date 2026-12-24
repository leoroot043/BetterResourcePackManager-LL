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

#if __has_include("mc/client/game/IClientInstance.h") && __has_include("mc/client/gui/GuiData.h")
#include "mc/client/game/IClientInstance.h"
#include "mc/client/gui/GuiData.h"
#define BRPM_HAS_GUI_DATA 1
#else
#define BRPM_HAS_GUI_DATA 0
#endif

namespace brpm::client_hooks {

namespace {

std::atomic<bool> gAllowInGameGlobalPacks{true};
std::atomic<bool> gHotReloadOnExit{true};
std::atomic<bool> gShowIndicator{true};
std::atomic<bool> gDebugLogging{false};
std::atomic<bool> gReloading{false};

#if BRPM_HAS_GUI_DATA
void showInGameMessage(IClientInstance& client, std::string const& message) {
    if (!gShowIndicator.load()) {
        return;
    }
    try {
        auto* gui = client.getGuiData();
        if (!gui) {
            ModLogger::getInstance().warn("In-game indicator skipped: GuiData is null.");
            return;
        }
        if constexpr (requires(GuiData& g, std::string const& m) { g.displayClientMessage(m, std::nullopt, false); }) {
            gui->displayClientMessage(message, std::nullopt, false);
        } else if constexpr (requires(GuiData& g, std::string const& m) { g.displayClientMessage(m, std::nullopt); }) {
            gui->displayClientMessage(message, std::nullopt);
        } else if constexpr (requires(GuiData& g, std::string const& m) { g.displayClientMessage(m); }) {
            gui->displayClientMessage(message);
        } else if constexpr (requires(GuiData& g, std::string const& m) { g.showPopupNotice(m, ""); }) {
            gui->showPopupNotice(message, "");
        } else {
            ModLogger::getInstance().warn("No matching GuiData message overload found at compile time.");
        }
    } catch (std::exception const& e) {
        ModLogger::getInstance().error(std::string("showInGameMessage() failed: ") + e.what());
    } catch (...) {
        ModLogger::getInstance().error("showInGameMessage() failed with unknown exception.");
    }
}
#else
void showInGameMessage(IClientInstance&, std::string const&) {
    ModLogger::getInstance().warn("GuiData headers unavailable in this build; in-game indicator skipped.");
}
#endif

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
        std::string msg = "§e[BRPM] Loaded v0.1.1 — waiting for pack manager (re-enter world or change a pack once).";
        log.warn("Reload skipped: MinecraftGame or ResourcePackManager pointer not captured yet.");
        showInGameMessage(client, msg);
        return;
    }
    if (gReloading.exchange(true)) {
        log.warn("Reload already in progress; ignoring duplicate trigger.");
        return;
    }
    try {
        log.info("Reloading active resource packs...");
        showInGameMessage(client, "§a[BRPM] Loaded v0.1.1 — Reloading resource packs...");
        game->$onActiveResourcePacksChanged(*mgr);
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
    log.info("F8 pressed (game hooks disabled in this build).");
    showInGameMessage(client, "§a[BRPM] Mod loaded v0.1.1 (hooks disabled in build).");
#endif
}

} // namespace brpm::client_hooks
