#pragma once

#include "mod/Config.h"

class IClientInstance;

namespace brpm::client_hooks {

void installHooks(Config const& config);
void uninstallHooks();
void requestInGamePackReload(IClientInstance& client);
void triggerReloadDirect();

} // namespace brpm::client_hooks
