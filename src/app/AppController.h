#pragma once

#include "config/ServerUiPolicy.h"

namespace noadservers::app {

class AppController {
public:
    static AppController& getInstance();

    bool load();
    bool enable(config::ServerUiPolicy const& policy);
    bool disable();
};

} // namespace noadservers::app
