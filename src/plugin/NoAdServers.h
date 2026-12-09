#pragma once

#include <optional>
#include <string_view>

#include "pl/cpp/Config.hpp"

namespace pl::mod {
class NativeMod;
}

namespace noadservers {

struct ModConfig {
    int  version{1};
    bool enabled{true};
    bool hideFeaturedServers{true};
    bool hideCreatorServers{true};
    bool hideConnectionWarning{true};
    bool bypassMobileDataWarning{true};
};

class NoAdServers {
public:
    static NoAdServers& getInstance();

    NoAdServers();

    [[nodiscard]] pl::mod::NativeMod& getSelf() const;

    bool load();
    bool enable();
    bool disable();
    bool unload();

private:
    pl::mod::NativeMod& mSelf;
    ModConfig           mConfig{};
};

} // namespace noadservers

template <>
struct pl::config::Schema<noadservers::ModConfig> {
    static constexpr std::string_view title       = "NoAdServers Android Config";
    static constexpr std::string_view description = "Client-only Android OreUI server tab cleanup mod options.";

    static constexpr FieldSchema field(std::string_view name) {
        if (name == "version") {
            return {.title = "Version", .description = {}, .minimum = std::nullopt, .maximum = std::nullopt, .readOnly = true};
        }
        if (name == "enabled") {
            return {.title = "Enabled", .description = "Turns NoAdServers on or off.", .minimum = std::nullopt, .maximum = std::nullopt, .readOnly = false};
        }
        if (name == "hideFeaturedServers") {
            return {.title = "Hide Featured Servers", .description = "Hides featured servers and bypasses the cloud-controlled V2 server tab.", .minimum = std::nullopt, .maximum = std::nullopt, .readOnly = false};
        }
        if (name == "hideCreatorServers") {
            return {.title = "Hide Creator Servers", .description = "Hides creator experience servers.", .minimum = std::nullopt, .maximum = std::nullopt, .readOnly = false};
        }
        if (name == "hideConnectionWarning") {
            return {.title = "Hide High-Ping Warning", .description = "Suppresses the high-ping connection warning banner.", .minimum = std::nullopt, .maximum = std::nullopt, .readOnly = false};
        }
        if (name == "bypassMobileDataWarning") {
            return {.title = "Bypass Mobile Data Warning", .description = "Allows joining servers on cellular data without the online-play-warning detour.", .minimum = std::nullopt, .maximum = std::nullopt, .readOnly = false};
        }
        return {};
    }
};
