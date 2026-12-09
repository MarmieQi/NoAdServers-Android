#pragma once

#include <cstddef>

namespace noadservers::resolve {

struct NetworkMonitorTarget {
    void*       facetCtor{nullptr};
    std::size_t monitorOffset{0};
    std::size_t vtableSlotOffset{0};

    [[nodiscard]] bool valid() const {
        return facetCtor != nullptr && monitorOffset != 0 && vtableSlotOffset != 0;
    }
};

NetworkMonitorTarget resolveNetworkMonitorTarget();

} // namespace noadservers::resolve
