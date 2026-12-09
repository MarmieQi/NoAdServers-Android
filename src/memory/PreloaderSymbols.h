#pragma once

#include <dlfcn.h>

namespace noadservers::memory {

template <class Fn>
Fn resolvePreloaderSymbol(char const* name) {
    void* symbol = dlsym(RTLD_DEFAULT, name);
    if (!symbol) {
        if (void* preloader = dlopen("libpreloader.so", RTLD_NOW | RTLD_NOLOAD)) {
            symbol = dlsym(preloader, name);
        }
    }
    return reinterpret_cast<Fn>(symbol);
}

} // namespace noadservers::memory
