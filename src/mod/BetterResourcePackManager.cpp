#include "mod/BetterResourcePackManager.h"

#include "ll/api/Config.h"
#include "ll/api/mod/RegisterHelper.h"
#include "mod/ModLogger.h"

#include <exception>
#include <string>

#if defined(BRPM_CLIENT_BUILD) && BRPM_CLIENT_BUILD
#include "hooks/ResourcePackHooks.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/input/KeyRegistry.h"
#endif

namespace brpm {

BetterResourcePackManager& BetterResourcePackManager::getInstance() {
    static BetterResourcePackManager instance;
    return instance;
}

bool BetterResourcePackManager::load() {
    auto& llLogger = getSelf().getLogger();
    auto& log      = ModLogger::getInstance();

    try {
        auto configDir = getSelf().getConfigDir();
        auto modDir    = configDir.parent_path();
        log.init(modDir / "logs" / "brpm.log", &llLogger);
        log.info("load() started (LeviLamina Client 26.60.x).");

        auto configPath = configDir / "config.json";
        if (!ll::config::loadConfig(mConfig, configPath)) {
            log.warn("Config missing or outdated at " + configPath.string() + ", writing defaults.");
            if (!ll::config::saveConfig(mConfig, configPath)) {
                log.error("Failed to save default config to " + configPath.string());
            } else {
                log.info("Default config written to " + configPath.string());
            }
        } else {
            log.info("Loaded config from " + configPath.string());
        }
        return true;
    } catch (std::exception const& e) {
        log.error(std::string("Exception in load(): ") + e.what());
        return false;
    } catch (...) {
        log.error("Unknown exception in load().");
        return false;
    }
}

bool BetterResourcePackManager::enable() {
    auto& log = ModLogger::getInstance();

    try {
        if (!mConfig.enabled) {
            log.info("Mod disabled via config.json.");
            return true;
        }

#if defined(BRPM_CLIENT_BUILD) && BRPM_CLIENT_BUILD
        client_hooks::installHooks(mConfig);

        auto& registry  = ll::input::KeyRegistry::getInstance();
        auto& reloadKey = registry.getOrCreateKey("reload_packs", {mConfig.reloadHotkey});
        reloadKey.registerButtonDownHandler([this](FocusImpact, IClientInstance& client) {
            try {
                ModLogger::getInstance().info("Reload hotkey pressed (KeyRegistry).");
                client_hooks::requestInGamePackReload(client);
            } catch (std::exception const& e) {
                ModLogger::getInstance().error(std::string("Hotkey handler exception: ") + e.what());
            } catch (...) {
                ModLogger::getInstance().error("Unknown exception in hotkey handler.");
            }
        });

        ll::event::EventBus::getInstance().emplaceListener<ll::event::KeyInputEvent>(
            [this](ll::event::KeyInputEvent& event) {
                if (!event.isDown()) {
                    return;
                }
                if (mConfig.debugLogging) {
                    ModLogger::getInstance().info(
                        "KeyInputEvent keyCode=" + std::to_string(event.keyCode())
                    );
                }
                if (event.keyCode() == mConfig.reloadHotkey) {
                    ModLogger::getInstance().info("Hotkey matched via KeyInputEvent!");
                    client_hooks::triggerReloadDirect();
                }
            }
        );
#else
        log.warn("Built without client target_type; client hooks inactive.");
#endif

        log.info("enable() completed successfully.");
        return true;
    } catch (std::exception const& e) {
        log.error(std::string("Exception in enable(): ") + e.what());
        return false;
    } catch (...) {
        log.error("Unknown exception in enable().");
        return false;
    }
}

bool BetterResourcePackManager::disable() {
    auto& log = ModLogger::getInstance();
    try {
#if defined(BRPM_CLIENT_BUILD) && BRPM_CLIENT_BUILD
        client_hooks::uninstallHooks();
#endif
        log.info("disable() completed.");
    } catch (std::exception const& e) {
        log.error(std::string("Exception in disable(): ") + e.what());
    } catch (...) {
        log.error("Unknown exception in disable().");
    }
    log.shutdown();
    return true;
}

} // namespace brpm

LL_REGISTER_MOD(brpm::BetterResourcePackManager, brpm::BetterResourcePackManager::getInstance());
