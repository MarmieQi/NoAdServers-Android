#include "plugin/NoAdServers.h"

#include "app/AppController.h"
#include "config/ServerUiPolicy.h"

#include "pl/cpp/Mod.hpp"
#include "pl/cpp/mod/RegisterHelper.hpp"

namespace noadservers {

NoAdServers& NoAdServers::getInstance() {
    static NoAdServers instance;
    return instance;
}

NoAdServers::NoAdServers() : mSelf(*pl::mod::NativeMod::current()) {}

pl::mod::NativeMod& NoAdServers::getSelf() const { return mSelf; }

bool NoAdServers::load() {
    pl::config::ConfigFile<ModConfig> configFile;
    if (!configFile.load()) {
        return false;
    }
    mConfig = configFile.value();
    return app::AppController::getInstance().load();
}

bool NoAdServers::enable() {
    if (!mConfig.enabled) {
        getSelf().getLogger().info("NoAdServers is disabled by config");
        return true;
    }
    config::ServerUiPolicy const policy{
        .hideFeaturedServers     = mConfig.hideFeaturedServers,
        .hideCreatorServers      = mConfig.hideCreatorServers,
        .hideConnectionWarning   = mConfig.hideConnectionWarning,
        .bypassMobileDataWarning = mConfig.bypassMobileDataWarning,
    };
    return app::AppController::getInstance().enable(policy);
}

bool NoAdServers::disable() { return app::AppController::getInstance().disable(); }

bool NoAdServers::unload() { return true; }

} // namespace noadservers

PL_REGISTER_MOD(noadservers::NoAdServers, noadservers::NoAdServers::getInstance());
