#include "mod/BetterResourcePackManager.h"

#include "ll/api/Config.h"
#include "ll/api/mod/RegisterHelper.h"

#if defined(BRPM_CLIENT_BUILD) && BRPM_CLIENT_BUILD
#include "hooks/ResourcePackHooks.h"
#include "ll/api/input/KeyRegistry.h"
#endif

namespace brpm {

BetterResourcePackManager& BetterResourcePackManager::getInstance() {
    static BetterResourcePackManager instance;
    return instance;
}

bool BetterResourcePackManager::load() {
    auto& logger     = getSelf().getLogger();
    auto  configPath = getSelf().getConfigDir() / "config.json";

    if (!ll::config::loadConfig(mConfig, configPath)) {
        logger.warn("Config not found or outdated at {}, writing defaults.", configPath.string());
        if (!ll::config::saveConfig(mConfig, configPath)) {
            logger.error("Failed to save default config to {}", configPath.string());
        }
    }

    logger.info("BetterResourcePackManager (LeviLamina Client 26.60.x) loaded.");
    return true;
}

bool BetterResourcePackManager::enable() {
    auto& logger = getSelf().getLogger();

    if (!mConfig.enabled) {
        logger.info("BetterResourcePackManager is disabled in config.json.");
        return true;
    }

#if defined(BRPM_CLIENT_BUILD) && BRPM_CLIENT_BUILD
    // Register a client hotkey (default F8) via LeviLamina's Input API
    auto& registry = ll::input::KeyRegistry::getInstance();
    auto& reloadKey = registry.getOrCreateKey("reload_packs", {mConfig.reloadHotkey});
    reloadKey.registerButtonDownHandler([this](FocusImpact, IClientInstance& client) {
        if (mConfig.debugLogging) {
            getSelf().getLogger().info("Reload hotkey triggered.");
        }
        client_hooks::requestInGamePackReload(client);
    });

    client_hooks::installHooks(mConfig, logger);
#else
    logger.warn("Built without client target_type; client hooks are inactive.");
#endif

    logger.info("BetterResourcePackManager enabled.");
    return true;
}

bool BetterResourcePackManager::disable() {
#if defined(BRPM_CLIENT_BUILD) && BRPM_CLIENT_BUILD
    client_hooks::uninstallHooks();
#endif
    getSelf().getLogger().info("BetterResourcePackManager disabled.");
    return true;
}

} // namespace brpm

LL_REGISTER_MOD(brpm::BetterResourcePackManager, brpm::BetterResourcePackManager::getInstance());
