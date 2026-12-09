#pragma once

#include "config/ServerUiPolicy.h"

namespace noadservers::platform {

bool installNetworkHook(config::ServerUiPolicy const& policy);
void uninstallNetworkHook();

} // namespace noadservers::platform
