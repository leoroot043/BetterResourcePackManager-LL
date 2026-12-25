#include "hooks/ResourcePackHooks.h"

#include "ll/api/memory/Hook.h"
#include "mod/ModLogger.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <exception>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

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
std::atomic<bool> gPackSettingsActive{false};
std::atomic<bool> gLastFullVanilla{true};

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
std::atomic<MinecraftGame*>       gGame{nullptr};
std::atomic<ResourcePackManager*> gPackManager{nullptr};
#endif

#ifdef _WIN32

struct RvaHookSlot {
    void*       target    = nullptr;
    void*       detour    = nullptr;
    bool        installed = false;
    std::string name;
};

using GeneralSettingsCtorFn = void* (*)(
    void* self,
    void* model,
    bool  isGlobalSettings,
    bool  reloadTexturePacksOnExit,
    void* initialPackId,
    void* arg5,
    void* arg6,
    void* arg7
);
using IsPreGameFn           = bool (*)(void* self);
using CanComposeFullStackFn = bool (*)(void* self);
using HandleMenuExitFn      = uint32_t (*)(void* closure);

GeneralSettingsCtorFn gOrigGeneralSettingsCtor = nullptr;
IsPreGameFn           gOrigIsPreGame           = nullptr;
CanComposeFullStackFn gOrigCanComposeFullStack = nullptr;
HandleMenuExitFn      gOrigHandleMenuExit      = nullptr;

RvaHookSlot gSlotGeneralSettingsCtor;
RvaHookSlot gSlotIsPreGame;
RvaHookSlot gSlotCanComposeFullStack;
RvaHookSlot gSlotHandleMenuExit;

void*                  gNopPatchAddr    = nullptr;
bool                   gNopPatchApplied = false;
std::array<uint8_t, 6> gNopOrigBytes{};

uintptr_t parseRva(std::string const& text) {
    if (text.empty()) {
        return 0;
    }
    try {
        return static_cast<uintptr_t>(std::stoull(text, nullptr, 0));
    } catch (...) {
        return 0;
    }
}

std::string formatBytes(uint8_t const* data, size_t count) {
    std::ostringstream oss;
    oss << std::uppercase << std::hex << std::setfill('0');
    for (size_t i = 0; i < count; ++i) {
        if (i > 0) {
            oss << ' ';
        }
        oss << std::setw(2) << static_cast<int>(data[i]);
    }
    return oss.str();
}

std::vector<uint8_t> parseHexBytes(std::string const& text) {
    std::vector<uint8_t> out;
    std::string          cleaned;
    cleaned.reserve(text.size());
    for (char c : text) {
        if (c == ' ' || c == '\t' || c == '-' || c == ':' || c == ',') {
            continue;
        }
        cleaned.push_back(c);
    }
    if (cleaned.empty() || (cleaned.size() % 2) != 0) {
        return out;
    }
    try {
        for (size_t i = 0; i < cleaned.size(); i += 2) {
            out.push_back(static_cast<uint8_t>(std::stoul(cleaned.substr(i, 2), nullptr, 16)));
        }
    } catch (...) {
        out.clear();
    }
    return out;
}

bool installRvaHook(
    RvaHookSlot&       slot,
    uintptr_t          base,
    std::string const& rvaText,
    void*              detour,
    void**             origOut,
    std::string_view   name
) {
    auto& log = ModLogger::getInstance();
    auto  rva = parseRva(rvaText);
    if (rva == 0) {
        log.warn("Skipped RVA hook " + std::string(name) + " (RVA is empty/0).");
        return false;
    }
    void* target = reinterpret_cast<void*>(base + rva);
    int   rc     = ll::memory::hook(target, detour, origOut, ll::memory::HookPriority::Normal, true);
    if (rc != 0) {
        log.error("Failed RVA hook " + std::string(name) + " at " + rvaText + " (code=" + std::to_string(rc) + ").");
        return false;
    }
    slot.target    = target;
    slot.detour    = detour;
    slot.installed = true;
    slot.name      = std::string(name);
    log.info("Installed RVA hook " + slot.name + " at " + rvaText + ".");
    return true;
}

void uninstallRvaHook(RvaHookSlot& slot) {
    if (!slot.installed || !slot.target || !slot.detour) {
        return;
    }
    ll::memory::unhook(slot.target, slot.detour, true);
    slot.installed = false;
    slot.target    = nullptr;
    slot.detour    = nullptr;
}

void applyGuardedNopPatch(uintptr_t base, Config const& config) {
    auto& log = ModLogger::getInstance();
    auto  rva = parseRva(config.rvaComposeFullStackNop);
    if (rva == 0) {
        return;
    }
    auto* addr = reinterpret_cast<uint8_t*>(base + rva);

    if (config.composeNopExpectedBytes.empty()) {
        if (config.debugLogging) {
            log.info(
                "Optional 6xNOP patch disabled (empty composeNopExpectedBytes). Current bytes at " +
                config.rvaComposeFullStackNop + ": " + formatBytes(addr, 6)
            );
        }
        return;
    }

    auto expected = parseHexBytes(config.composeNopExpectedBytes);
    if (expected.size() != 6) {
        log.warn("Optional 6xNOP patch skipped: composeNopExpectedBytes must be exactly 6 hex bytes.");
        return;
    }

    if (std::memcmp(addr, expected.data(), 6) != 0) {
        log.warn(
            "Optional 6xNOP patch skipped: byte mismatch at " + config.rvaComposeFullStackNop +
            " (found: " + formatBytes(addr, 6) + ", expected: " + formatBytes(expected.data(), 6) + ")."
        );
        return;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(addr, 6, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        log.error("Optional 6xNOP patch failed: VirtualProtect returned false.");
        return;
    }
    std::memcpy(gNopOrigBytes.data(), addr, 6);
    std::memset(addr, 0x90, 6);
    DWORD dummy = 0;
    VirtualProtect(addr, 6, oldProtect, &dummy);
    FlushInstructionCache(GetCurrentProcess(), addr, 6);

    gNopPatchAddr    = addr;
    gNopPatchApplied = true;
    log.info("Applied guarded 6xNOP patch at " + config.rvaComposeFullStackNop + ".");
}

void revertGuardedNopPatch() {
    if (!gNopPatchApplied || !gNopPatchAddr) {
        return;
    }
    DWORD oldProtect = 0;
    if (VirtualProtect(gNopPatchAddr, 6, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        std::memcpy(gNopPatchAddr, gNopOrigBytes.data(), 6);
        DWORD dummy = 0;
        VirtualProtect(gNopPatchAddr, 6, oldProtect, &dummy);
        FlushInstructionCache(GetCurrentProcess(), gNopPatchAddr, 6);
    }
    gNopPatchApplied = false;
    gNopPatchAddr    = nullptr;
}

void* detourGeneralSettingsCtor(
    void* self,
    void* model,
    bool  isGlobalSettings,
    bool  reloadTexturePacksOnExit,
    void* initialPackId,
    void* arg5,
    void* arg6,
    void* arg7
) {
    bool effGlobal = isGlobalSettings;
    bool effReload = reloadTexturePacksOnExit;

    // Only intervene when opened IN-WORLD (isGlobalSettings == false).
    // Leave Main Menu Settings (isGlobalSettings == true) untouched.
    if (!isGlobalSettings && gAllowInGameGlobalPacks.load(std::memory_order_relaxed)) {
        gPackSettingsActive.store(true, std::memory_order_seq_cst);
        effGlobal = true;
        effReload = gHotReloadOnExit.load(std::memory_order_relaxed);
    } else {
        gPackSettingsActive.store(false, std::memory_order_seq_cst);
    }

    if (gDebugLogging.load(std::memory_order_relaxed)) {
        ModLogger::getInstance().info(
            std::string("[Hook] GeneralSettingsScreenController::ctor (inGlobal=") +
            (isGlobalSettings ? "true" : "false") + " -> effGlobal=" + (effGlobal ? "true" : "false") +
            ", effReload=" + (effReload ? "true" : "false") + ")"
        );
    }

    return gOrigGeneralSettingsCtor(self, model, effGlobal, effReload, initialPackId, arg5, arg6, arg7);
}

bool detourIsPreGame(void* self) {
    if (gAllowInGameGlobalPacks.load(std::memory_order_relaxed) &&
        gPackSettingsActive.load(std::memory_order_relaxed)) {
        return true;
    }
    return gOrigIsPreGame ? gOrigIsPreGame(self) : false;
}

bool detourCanComposeFullStack(void* self) {
    if (gAllowInGameGlobalPacks.load(std::memory_order_relaxed)) {
        return true;
    }
    return gOrigCanComposeFullStack ? gOrigCanComposeFullStack(self) : false;
}

uint32_t detourHandleMenuExit(void* closure) {
    bool wasInWorldSettings = gPackSettingsActive.load(std::memory_order_acquire);

    if (wasInWorldSettings && closure && gHotReloadOnExit.load(std::memory_order_relaxed)) {
        // Verified from 0x5177070 disassembly (1.26.60.5):
        //   [closure + 0x8]       = SettingsScreenController*
        //   [ctrl + 0x1089]       = mNavigateToMenuOnExit (leave 0 to stay in world)
        //   [ctrl + 0x108A]       = mReloadTexturePacksOnExit (set 1 -> calls 0x51EDE60 on [ctrl + 0x14F8])
        auto* settingsCtrl = *reinterpret_cast<uint8_t**>(reinterpret_cast<uint8_t*>(closure) + 0x8);
        if (settingsCtrl) {
            auto* navFlag    = settingsCtrl + 0x1089;
            auto* reloadFlag = settingsCtrl + 0x108A;
            auto* subCtrl    = *reinterpret_cast<void**>(settingsCtrl + 0x14F8);

            if (gDebugLogging.load(std::memory_order_relaxed)) {
                ModLogger::getInstance().info(
                    "[Hook] _handleMenuExitButton (inWorld=true; nav=" + std::to_string(*navFlag) +
                    ", reload=" + std::to_string(*reloadFlag) +
                    ", subCtrl=" + (subCtrl ? "valid" : "null") + " -> setting reload=1)"
                );
            }

            if (subCtrl) {
                *reloadFlag = 1;
            }
        }
    } else if (gDebugLogging.load(std::memory_order_relaxed)) {
        ModLogger::getInstance().info(
            std::string("[Hook] _handleMenuExitButton (inWorld=") +
            (wasInWorldSettings ? "true" : "false") + ", untouched)"
        );
    }

    uint32_t res = gOrigHandleMenuExit ? gOrigHandleMenuExit(closure) : 0;
    gPackSettingsActive.store(false, std::memory_order_release);
    return res;
}

#endif // _WIN32

#if BRPM_HAS_GUI_DATA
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
#else
void showInGameMessage(IClientInstance&, std::string const&) {}
#endif

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS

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
        log.info("Installed LeviLamina symbol hooks (26.60.14).");
    } catch (std::exception const& e) {
        log.error(std::string("Failed to install symbol hooks: ") + e.what());
    } catch (...) {
        log.error("Failed to install symbol hooks: unknown exception.");
    }
#else
    log.warn("Built without --enable_game_hooks=y; symbol hooks disabled.");
#endif

#ifdef _WIN32
    if (config.allowInGameGlobalPacks) {
        auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        installRvaHook(
            gSlotGeneralSettingsCtor,
            base,
            config.rvaGeneralSettingsCtor,
            reinterpret_cast<void*>(&detourGeneralSettingsCtor),
            reinterpret_cast<void**>(&gOrigGeneralSettingsCtor),
            "GeneralSettingsScreenController::ctor"
        );
        installRvaHook(
            gSlotIsPreGame,
            base,
            config.rvaIsPreGame,
            reinterpret_cast<void*>(&detourIsPreGame),
            reinterpret_cast<void**>(&gOrigIsPreGame),
            "ClientInstance::isPreGame"
        );
        installRvaHook(
            gSlotCanComposeFullStack,
            base,
            config.rvaCanComposeFullStack,
            reinterpret_cast<void*>(&detourCanComposeFullStack),
            reinterpret_cast<void**>(&gOrigCanComposeFullStack),
            "canComposeFullStack"
        );
        installRvaHook(
            gSlotHandleMenuExit,
            base,
            config.rvaHandleMenuExitButton,
            reinterpret_cast<void*>(&detourHandleMenuExit),
            reinterpret_cast<void**>(&gOrigHandleMenuExit),
            "_handleMenuExitButton"
        );
        applyGuardedNopPatch(base, config);
    }
#endif
}

void uninstallHooks() {
#ifdef _WIN32
    revertGuardedNopPatch();
    uninstallRvaHook(gSlotHandleMenuExit);
    uninstallRvaHook(gSlotCanComposeFullStack);
    uninstallRvaHook(gSlotIsPreGame);
    uninstallRvaHook(gSlotGeneralSettingsCtor);
    gPackSettingsActive.store(false, std::memory_order_release);
#endif

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
    ActivePacksChangedHook::unhook();
    ComposeFullStackHook::unhook();
    gGame.store(nullptr, std::memory_order_release);
    gPackManager.store(nullptr, std::memory_order_release);
#endif
    ModLogger::getInstance().info("Uninstalled hooks.");
}

void triggerReloadDirect(std::string_view reason) {
    auto& log = ModLogger::getInstance();

#if defined(BRPM_ENABLE_GAME_HOOKS) && BRPM_ENABLE_GAME_HOOKS
    auto* game = gGame.load(std::memory_order_acquire);
    if (!game) {
        log.warn("Reload skipped (" + std::string(reason) + "): MinecraftGame not captured yet.");
        return;
    }
    if (gReloading.exchange(true)) {
        log.warn("Reload already in progress; ignoring duplicate trigger.");
        return;
    }
    try {
        auto& clientMgr = game->getResourcePackManager();
        clientMgr._composeFullStack();
        game->onActiveResourcePacksChanged(clientMgr);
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

void requestInGamePackReload(IClientInstance& client) {
    showInGameMessage(client, "§a[BRPM] Reloading resource packs...");
    triggerReloadDirect("manual request");
}

} // namespace brpm::client_hooks
