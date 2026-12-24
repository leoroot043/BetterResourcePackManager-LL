# BetterResourcePackManager (LeviLamina PC Client 26.60.x)

Clean-room C++ starter project targeting **LeviLamina Client `26.60.*`** (Minecraft Bedrock Windows **`1.26.60.5`**, shown as **Stable 26.60** in LeviLauncher).

## Prerequisites (Windows x64)
1. **Visual Studio 2022** (Community or Build Tools) with **Desktop development with C++** + Windows SDK.
2. **LLVM** (`LLVM-<version>-win64.exe`, added to `PATH` so `clang-cl` is available).
3. **xmake** (`winget install xmake-io.xmake` or official installer).

## Build Locally
Open PowerShell in this folder and run:

```powershell
xmake repo -u
xmake f -y -p windows -a x64 -m release --target_type=client
xmake
```

The built mod is output to `bin\BetterResourcePackManager\` containing `BetterResourcePackManager.dll` and `manifest.json`.

> **Tip (No local compiler?):** Push this folder to a GitHub repository and run the included `.github/workflows/build.yml` workflow to compile the `.dll` in GitHub Actions on `windows-latest`.

## Enabling Internal Game Hooks
To keep the first build compiling cleanly across `26.60.*` minor SDK updates, the low-level Minecraft hooks in `src-client/hooks/ResourcePackHooks.cpp` are behind `--enable_game_hooks=y`:

1. Run the base build once so `xmake` downloads the `levilamina 26.60.*` client SDK headers into `%LOCALAPPDATA%\.xmake\packages\l\levilamina\`.
2. Verify the exact parameter lists of `ResourcePackManager::_composeFullStack`, `MinecraftGame::_onActiveResourcePacksChanged`, and `SettingsScreenController::_handleMenuExitButton` in those headers.
3. Rebuild with:
   ```powershell
   xmake f -y -p windows -a x64 -m release --target_type=client --enable_game_hooks=y
   xmake
   ```

## Install in LeviLauncher (Stable 26.60)
1. In **LeviLauncher**, select your **Stable 26.60** (`1.26.60.5`) instance with LeviLamina Client `26.60.x` installed.
2. Copy the `bin\BetterResourcePackManager\` folder into `<instance>\mods\BetterResourcePackManager\`.
3. Launch Minecraft. A default config is created at `mods\BetterResourcePackManager\config\config.json` (default reload hotkey: `F8`).
