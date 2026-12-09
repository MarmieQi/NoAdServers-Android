#include "app/AppController.h"

#include "platform/android/AssetHook.h"
#include "platform/android/NetworkHook.h"

namespace noadservers::app {

AppController& AppController::getInstance() {
    static AppController instance;
    return instance;
}

bool AppController::load() { return true; }

bool AppController::enable(config::ServerUiPolicy const& policy) {
    if (!platform::installAssetHook(policy)) {
        return false;
    }
    platform::installNetworkHook(policy);
    return true;
}

bool AppController::disable() {
    platform::uninstallNetworkHook();
    platform::uninstallAssetHook();
    return true;
}

} // namespace noadservers::app
