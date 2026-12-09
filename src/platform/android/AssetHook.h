#pragma once

#include "config/ServerUiPolicy.h"

namespace noadservers::platform {

bool installAssetHook(config::ServerUiPolicy const& policy);
void uninstallAssetHook();

} // namespace noadservers::platform
