#include "platform/android/NetworkHook.h"

#include "platform/android/Log.h"
#include "resolve/AssetHookResolver.h"
#include "resolve/NetworkMonitorResolver.h"

#include <atomic>
#include <cstdint>
#include <mutex>

namespace noadservers::platform {
namespace {

constexpr int kPlHookPriorityNormal = 200;

using FacetCtorFn       = void* (*)(void* self, void* a2, void* a3);
using IsNetAllowedFn    = bool (*)(void* self, int netType);

resolve::PreloaderHookApi     gHookApi{};
resolve::NetworkMonitorTarget gTarget{};
config::ServerUiPolicy        gPolicy{};

FacetCtorFn    gOriginFacetCtor{nullptr};
IsNetAllowedFn gOriginIsNetAllowed{nullptr};
void*          gIsNetAllowedAddr{nullptr};

std::mutex        gNetworkHookMutex;
std::atomic<bool> gCtorHooked{false};
std::atomic<bool> gMonitorHooked{false};

bool detourIsNetworkTypeAllowed(void* self, int netType) {
    if (netType == 1 && gPolicy.bypassMobileDataWarning) {
        return gOriginIsNetAllowed ? gOriginIsNetAllowed(self, 0) : true;
    }
    return gOriginIsNetAllowed ? gOriginIsNetAllowed(self, netType) : false;
}

void* detourNetworkFacetCtor(void* self, void* a2, void* a3) {
    void* ret = gOriginFacetCtor ? gOriginFacetCtor(self, a2, a3) : self;

    if (gMonitorHooked.load(std::memory_order_acquire) || !self) {
        return ret;
    }

    std::lock_guard lock(gNetworkHookMutex);
    if (gMonitorHooked.load(std::memory_order_relaxed)) {
        return ret;
    }

    auto* monitor = *reinterpret_cast<void**>(reinterpret_cast<std::uintptr_t>(self) + gTarget.monitorOffset);
    if (!monitor) {
        return ret;
    }
    auto** vtable = *reinterpret_cast<void***>(monitor);
    if (!vtable) {
        return ret;
    }
    void* fnAddr = vtable[gTarget.vtableSlotOffset / sizeof(void*)];
    if (!fnAddr) {
        return ret;
    }

    void* origVoid = nullptr;
    if (gHookApi.hook(fnAddr, reinterpret_cast<void*>(&detourIsNetworkTypeAllowed), &origVoid, kPlHookPriorityNormal) == 0) {
        gOriginIsNetAllowed = reinterpret_cast<IsNetAllowedFn>(origVoid);
        gIsNetAllowedAddr   = fnAddr;
        gMonitorHooked.store(true, std::memory_order_release);
        logInfo("NetworkMonitor hook installed (slot=0x%zx)", gTarget.vtableSlotOffset);
    } else {
        logError("Failed to hook NetworkMonitor slot=0x%zx", gTarget.vtableSlotOffset);
    }
    return ret;
}

} // namespace

bool installNetworkHook(config::ServerUiPolicy const& policy) {
    gPolicy = policy;
    if (!policy.bypassMobileDataWarning) {
        return true;
    }
    if (gCtorHooked.load(std::memory_order_acquire) || gMonitorHooked.load(std::memory_order_acquire)) {
        return true;
    }

    std::lock_guard lock(gNetworkHookMutex);
    if (gCtorHooked.load(std::memory_order_relaxed) || gMonitorHooked.load(std::memory_order_relaxed)) {
        return true;
    }

    gHookApi = resolve::resolvePreloaderHookApi();
    gTarget  = resolve::resolveNetworkMonitorTarget();
    if (!gHookApi.valid() || !gTarget.valid()) {
        logInfo("NetworkMonitor target not resolved yet (ctor=%p monOff=0x%zx vtOff=0x%zx)",
                gTarget.facetCtor,
                gTarget.monitorOffset,
                gTarget.vtableSlotOffset);
        return false;
    }

    void* origVoid = nullptr;
    if (gHookApi.hook(gTarget.facetCtor, reinterpret_cast<void*>(&detourNetworkFacetCtor), &origVoid, kPlHookPriorityNormal) != 0) {
        logError("Failed to hook core.device.network ctor");
        return false;
    }
    gOriginFacetCtor = reinterpret_cast<FacetCtorFn>(origVoid);
    gCtorHooked.store(true, std::memory_order_release);
    logInfo("Resolved core.device.network ctor (monOff=0x%zx vtOff=0x%zx)",
            gTarget.monitorOffset,
            gTarget.vtableSlotOffset);
    return true;
}

void uninstallNetworkHook() {
    std::lock_guard lock(gNetworkHookMutex);
    if (!gHookApi.valid()) return;

    if (gMonitorHooked.load(std::memory_order_relaxed) && gIsNetAllowedAddr) {
        gHookApi.unhook(gIsNetAllowedAddr, reinterpret_cast<void*>(&detourIsNetworkTypeAllowed));
        gMonitorHooked.store(false, std::memory_order_release);
        gIsNetAllowedAddr   = nullptr;
        gOriginIsNetAllowed = nullptr;
    }
    if (gCtorHooked.load(std::memory_order_relaxed) && gTarget.facetCtor) {
        gHookApi.unhook(gTarget.facetCtor, reinterpret_cast<void*>(&detourNetworkFacetCtor));
        gCtorHooked.store(false, std::memory_order_release);
        gOriginFacetCtor = nullptr;
    }
}

} // namespace noadservers::platform
