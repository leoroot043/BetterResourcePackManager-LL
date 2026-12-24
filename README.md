# BetterResourcePackManager (LeviLamina PC Client 26.60.x)

Clean-room C++ mod targeting **LeviLamina Client `26.60.*`** (Minecraft Bedrock Windows **`1.26.60.5`** / **Stable 26.60**).

## Features in v0.1.1
- **Mod-local log file:** Writes timestamped startup, hook, hotkey, and error logs directly to `mods/BetterResourcePackManager/logs/brpm.log`.
- **In-game indicator:** Pressing **`F8`** in-game displays a chat/HUD status notice (`[BRPM] Loaded v0.1.1 — Reloading resource packs...`, or any error in red) and triggers a live resource pack reload.
- **Verified `26.60.14` hooks:** Hooks `ResourcePackManager::_composeFullStack` and `MinecraftGame::_onActiveResourcePacksChanged` with exact `26.60.14` signatures.

## Install in LeviLauncher (Stable 26.60)
1. Download `BetterResourcePackManager-client-26.60-win64` from your GitHub Actions run.
2. Extract `BetterResourcePackManager.dll` and `manifest.json` directly into:
   `<instance>/mods/BetterResourcePackManager/`
3. Launch Minecraft and check `mods/BetterResourcePackManager/logs/brpm.log` or press **`F8`** inside a world.
