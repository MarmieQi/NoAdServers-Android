cmake_minimum_required(VERSION 3.22)

project(noadservers_android LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(MOD_ID "NoAdServers" CACHE STRING "LeviLauncher mod package directory name")
set(MOD_NAME "NoAdServers" CACHE STRING "LeviLauncher mod display name")
set(MOD_AUTHOR "Cat66" CACHE STRING "LeviLauncher mod author")
set(MOD_VERSION "26.70.0")
set(MOD_LIBRARY_NAME "noadservers" CACHE STRING "Native library name without lib prefix or .so suffix")
set(MOD_MINECRAFT_VERSIONS "[\"1.26.7*\", \"26.7*\"]")
set(MOD_ICON "" CACHE STRING "Optional package-relative icon path")

if(NOT ANDROID)
    enable_testing()
    add_executable(noadservers_logic_tests
        tests/bundle_patcher_tests.cpp
        src/oreui/BundleSymbolResolver.cpp
        src/oreui/BundlePatcher.cpp
    )
    target_include_directories(noadservers_logic_tests PRIVATE src)
    target_compile_features(noadservers_logic_tests PRIVATE cxx_std_20)
    if(EXISTS "D:/games/LeviLauncher/MC/Instances/1.26.60.05/data/gui/dist/hbui/index-018f0e6740b840233f22.js")
        target_compile_definitions(noadservers_logic_tests PRIVATE
            CSUI_REAL_BUNDLE_PATH="D:/games/LeviLauncher/MC/Instances/1.26.60.05/data/gui/dist/hbui/index-018f0e6740b840233f22.js"
        )
    endif()
    add_test(NAME bundle_patcher_tests COMMAND noadservers_logic_tests)
    return()
endif()

include(FetchContent)
set(LEVI_PRELOADER_ROOT "" CACHE PATH "Path to preloader-android checkout")
if(LEVI_PRELOADER_ROOT STREQUAL "" AND EXISTS "D:/MinecraftCode/LHolo-Android/build-arm64-v8a/_deps/preloader_android-src/include/pl/Mod.hpp")
    set(LEVI_PRELOADER_ROOT "D:/MinecraftCode/LHolo-Android/build-arm64-v8a/_deps/preloader_android-src")
endif()
if(LEVI_PRELOADER_ROOT STREQUAL "")
    FetchContent_Declare(
        preloader_android
        GIT_REPOSITORY https://github.com/LiteLDev/preloader-android.git
        GIT_TAG 175ef8251f4fe234ab46f7661dc1785bbf7e2ec9
    )
    FetchContent_MakeAvailable(preloader_android)
    set(LEVI_PRELOADER_ROOT "${preloader_android_SOURCE_DIR}")
endif()

if(NOT EXISTS "${LEVI_PRELOADER_ROOT}/src/pl/cpp/Mod.hpp" AND NOT EXISTS "${LEVI_PRELOADER_ROOT}/include/pl/Mod.hpp")
    message(FATAL_ERROR "LEVI_PRELOADER_ROOT must point to a preloader-android checkout: ${LEVI_PRELOADER_ROOT}")
endif()

set(_LHOLO_DEPS "D:/MinecraftCode/LHolo-Android/build-arm64-v8a/_deps")
if(EXISTS "${_LHOLO_DEPS}/nlohmann_json-src/CMakeLists.txt")
    set(FETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON "${_LHOLO_DEPS}/nlohmann_json-src")
endif()
if(EXISTS "${_LHOLO_DEPS}/boost_pfr-src/CMakeLists.txt")
    set(FETCHCONTENT_SOURCE_DIR_BOOST_PFR "${_LHOLO_DEPS}/boost_pfr-src")
endif()
if(EXISTS "${_LHOLO_DEPS}/magic_enum-src/CMakeLists.txt")
    set(FETCHCONTENT_SOURCE_DIR_MAGIC_ENUM "${_LHOLO_DEPS}/magic_enum-src")
endif()

FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
)
FetchContent_Declare(
    boost_pfr
    GIT_REPOSITORY https://github.com/boostorg/pfr.git
    GIT_TAG boost-1.88.0
)
FetchContent_Declare(
    magic_enum
    GIT_REPOSITORY https://github.com/Neargye/magic_enum.git
    GIT_TAG v0.9.7
)
FetchContent_MakeAvailable(nlohmann_json boost_pfr magic_enum)

find_program(NODE_EXECUTABLE NAMES node REQUIRED)
set(CSUI_FRONTEND_BUNDLE "${CMAKE_CURRENT_SOURCE_DIR}/frontend/dist/no-ad-servers.js")
set(CSUI_EMBEDDED_JS "${CMAKE_CURRENT_BINARY_DIR}/generated/noadservers_js.c")

add_custom_command(
    OUTPUT "${CSUI_EMBEDDED_JS}"
    COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/frontend/build.mjs"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
    COMMAND "${CMAKE_COMMAND}"
        -DINPUT="${CSUI_FRONTEND_BUNDLE}"
        -DOUTPUT="${CSUI_EMBEDDED_JS}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_js.cmake"
    DEPENDS
        frontend/build.mjs
        frontend/src/index.tsx
        frontend/src/runtime.ts
        frontend/src/ServerTabPage.tsx
        cmake/embed_js.cmake
    COMMENT "Building and embedding NoAdServers frontend JS"
    VERBATIM
)
add_custom_target(noadservers_frontend_embed DEPENDS "${CSUI_EMBEDDED_JS}")

add_library(${MOD_LIBRARY_NAME} SHARED
    src/plugin/NoAdServers.cpp
    src/app/AppController.cpp
    src/oreui/BundleSymbolResolver.cpp
    src/oreui/BundlePatcher.cpp
    src/resolve/AssetHookResolver.cpp
    src/resolve/NetworkMonitorResolver.cpp
    src/platform/android/AssetHook.cpp
    src/platform/android/NetworkHook.cpp
    "${CSUI_EMBEDDED_JS}"
)
add_dependencies(${MOD_LIBRARY_NAME} noadservers_frontend_embed)

set_target_properties(${MOD_LIBRARY_NAME} PROPERTIES
    OUTPUT_NAME "${MOD_LIBRARY_NAME}"
)

target_include_directories(${MOD_LIBRARY_NAME} PRIVATE
    src
    "${LEVI_PRELOADER_ROOT}/src"
    "${LEVI_PRELOADER_ROOT}/include"
)

target_compile_options(${MOD_LIBRARY_NAME} PRIVATE
    $<$<COMPILE_LANG_AND_ID:CXX,Clang,GNU>:-Wall -Wextra -Wpedantic -fvisibility=hidden -fvisibility-inlines-hidden>
)

target_link_options(${MOD_LIBRARY_NAME} PRIVATE
    "-Wl,-z,max-page-size=16384"
)

find_library(log-lib log REQUIRED)
find_library(android-lib android REQUIRED)
target_link_libraries(${MOD_LIBRARY_NAME} PRIVATE
    ${log-lib}
    ${android-lib}
    nlohmann_json::nlohmann_json
    Boost::pfr
    magic_enum::magic_enum
)

if(NOT CMAKE_STRIP)
    message(FATAL_ERROR "CMAKE_STRIP is required to strip the generated library.")
endif()

add_custom_command(TARGET ${MOD_LIBRARY_NAME} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:${MOD_LIBRARY_NAME}>" "${CMAKE_CURRENT_BINARY_DIR}/lib${MOD_LIBRARY_NAME}_sym.so"
    COMMAND "${CMAKE_STRIP}" --strip-unneeded "$<TARGET_FILE:${MOD_LIBRARY_NAME}>"
    COMMENT "Stripping symbols from $<TARGET_FILE_NAME:${MOD_LIBRARY_NAME}>"
    VERBATIM
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/manifest.json.in"
    "${CMAKE_CURRENT_BINARY_DIR}/manifest.json"
    @ONLY
)

set(LEVI_PACKAGE_ROOT "${CMAKE_CURRENT_BINARY_DIR}/package")
set(LEVI_PACKAGE_FILE "${CMAKE_CURRENT_BINARY_DIR}/NoAdServers-Android-${CMAKE_ANDROID_ARCH_ABI}-v${MOD_VERSION}.levipack")

add_custom_target(levi_package
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${LEVI_PACKAGE_ROOT}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${LEVI_PACKAGE_ROOT}"
    COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:${MOD_LIBRARY_NAME}>" "${LEVI_PACKAGE_ROOT}/lib${MOD_LIBRARY_NAME}.so"
    COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_BINARY_DIR}/manifest.json" "${LEVI_PACKAGE_ROOT}/manifest.json"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/config" "${LEVI_PACKAGE_ROOT}/config"
    COMMAND "${CMAKE_COMMAND}" -E chdir "${LEVI_PACKAGE_ROOT}" "${CMAKE_COMMAND}" -E tar "cf" "${LEVI_PACKAGE_FILE}" --format=zip "."
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    DEPENDS ${MOD_LIBRARY_NAME}
    COMMENT "Packaging ${MOD_ID} for LeviLauncher"
    VERBATIM
)
