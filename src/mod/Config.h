#pragma once

#include <string>

namespace brpm {

struct Config {
    int  version                 = 2;
    bool enabled                 = true;
    bool allowInGameGlobalPacks  = true;
    bool hotReloadOnSettingsExit = true;
    bool showInGameIndicator     = true;
    bool debugLogging            = true;
    int  reloadHotkey            = 0; // 0 = disabled (Settings menu is primary)

    // Windows 1.26.60.5 RVAs (hex strings parsed at runtime)
    std::string rvaGeneralSettingsCtor  = "0x51C8D30";
    std::string rvaIsPreGame            = "0x65B04B0";
    std::string rvaCanComposeFullStack  = "0x8C1B10";
    std::string rvaHandleMenuExitButton = "0x5177070";

    // Optional guarded 6xNOP patch at +0x17CC08F (empty = disabled safely)
    std::string rvaComposeFullStackNop  = "0x17CC08F";
    std::string composeNopExpectedBytes = "";
};

} // namespace brpm
