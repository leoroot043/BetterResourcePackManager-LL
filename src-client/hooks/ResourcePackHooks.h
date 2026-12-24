#pragma once

#include "ll/api/io/Logger.h"
#include "mod/Config.h"

class IClientInstance;

namespace brpm::client_hooks {

void installHooks(Config const& config, ll::io::Logger& logger);
void uninstallHooks();
void requestInGamePackReload(IClientInstance& client);

} // namespace brpm::client_hooks
