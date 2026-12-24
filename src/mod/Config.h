#pragma once

namespace brpm {

struct Config {
    int  version                 = 1;
    bool enabled                 = true;
    bool allowInGameGlobalPacks  = true;
    bool hotReloadOnSettingsExit = true;
    bool showInGameIndicator     = true;
    bool debugLogging            = false;
    int  reloadHotkey            = 0x77; // VK_F8 (Windows virtual key code)
};

} // namespace brpm
