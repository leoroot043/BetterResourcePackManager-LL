void triggerReloadDirect(std::string_view reason) {
    auto& log = ModLogger::getInstance();

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
    auto* game = gGame.load(std::memory_order_acquire);
    auto* mgr  = gPackManager.load(std::memory_order_acquire);
    if (!game || !mgr) {
        log.warn("Reload skipped (" + std::string(reason) + "): MinecraftGame or ResourcePackManager not captured yet.");
        return;
    }
    if (gReloading.exchange(true)) {
        log.warn("Reload already in progress; ignoring duplicate trigger.");
        return;
    }
    try {
        bool fullVanilla = gLastFullVanilla.load(std::memory_order_acquire);
        log.info("Composing full pack stack (" + std::string(reason) + ")...");
        mgr->_composeFullStack();
        log.info("Reloading active resource packs (" + std::string(reason) + ")...");
        game->_onActiveResourcePacksChanged(*mgr, fullVanilla);
        log.info("Resource pack reload completed (" + std::string(reason) + ").");
    } catch (std::exception const& e) {
        log.error(std::string("Reload failed: ") + e.what());
    } catch (...) {
        log.error("Reload failed with unknown exception.");
    }
    gReloading.store(false);
#else
    log.warn("Reload ignored (" + std::string(reason) + "): game hooks disabled.");
#endif
}
