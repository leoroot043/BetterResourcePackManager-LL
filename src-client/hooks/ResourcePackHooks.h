#pragma once

#include "mod/Config.h"

#include <string_view>

class IClientInstance;

namespace brpm::client_hooks {

void installHooks(Config const& config);
void uninstallHooks();
void requestInGamePackReload(IClientInstance& client);
void triggerReloadDirect(std::string_view reason = "direct");

} // namespace brpm::client_hooks
