cmake_minimum_required(VERSION 3.25)

project(henyali
    VERSION 0.2.0
    DESCRIPTION "Henyali (হেঁয়ালি) Zero-Knowledge Encrypted Workspace & Vault"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Options
option(HENYALI_BUILD_DESKTOP "Build Windows Desktop WebView2 host" ${WIN32})
option(HENYALI_BUILD_SERVER  "Build Henyali zero-knowledge HTTP server (henyali-server)" ON)
option(HENYALI_BUILD_TESTS   "Build Catch2 unit/integration/E2E tests" ON)
option(HENYALI_BUILD_FUZZERS "Build libFuzzer targets (Clang only)" OFF)
option(HENYALI_ENABLE_SANITIZERS "Enable ASan+UBSan on non-MSVC compilers" OFF)
option(HENYALI_ENABLE_TSAN    "Enable TSan on non-MSVC compilers" OFF)

# Optional build-time Google OAuth Desktop credentials (never commit real values to git)
set(HENYALI_DEFAULT_GOOGLE_CLIENT_ID "" CACHE STRING "Optional build-time Google OAuth Desktop Client ID")
set(HENYALI_DEFAULT_GOOGLE_CLIENT_SECRET "" CACHE STRING "Optional build-time Google OAuth Desktop Client Secret")
# Optional build-time Henyali Cloud Auth Broker URL (e.g. https://henyali.deno.dev)
set(HENYALI_DEFAULT_CLOUD_AUTH_URL "" CACHE STRING "Optional build-time Henyali Cloud Auth Broker base URL")

# Shared strict warnings & hardening interface target
add_library(henyali_warnings INTERFACE)

if(MSVC)
    target_compile_options(henyali_warnings INTERFACE
        /W4
        /WX
        /permissive-
        /utf-8
        /Zc:__cplusplus
        /sdl
        /guard:cf
        /wd4251 # DLL interface warning for header-only templates
    )
    target_compile_definitions(henyali_warnings INTERFACE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        _CRT_SECURE_NO_WARNINGS
        _WIN32_WINNT=0x0A00
        UNICODE
        _UNICODE
    )
    target_link_options(henyali_warnings INTERFACE
        /DYNAMICBASE
        /NXCOMPAT
        /GUARD:CF
        /HIGHENTROPYVA
    )
else()
    target_compile_options(henyali_warnings INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
        -Wconversion
        -Wshadow
        -Wformat=2
        -fstack-protector-strong
        -fPIE
    )
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT HENYALI_ENABLE_SANITIZERS AND NOT HENYALI_ENABLE_TSAN)
        target_compile_definitions(henyali_warnings INTERFACE _FORTIFY_SOURCE=2)
    endif()
    if(UNIX AND NOT APPLE)
        target_link_options(henyali_warnings INTERFACE
            -pie
            -Wl,-z,relro
            -Wl,-z,now
        )
    endif()
    if(HENYALI_ENABLE_SANITIZERS)
        target_compile_options(henyali_warnings INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
        target_link_options(henyali_warnings INTERFACE -fsanitize=address,undefined)
    elseif(HENYALI_ENABLE_TSAN)
        target_compile_options(henyali_warnings INTERFACE -fsanitize=thread -fno-omit-frame-pointer -g)
        target_link_options(henyali_warnings INTERFACE -fsanitize=thread)
    endif()
endif()

# External dependencies (all strictly permissive licenses)
find_package(OpenSSL 3.2 REQUIRED)
find_package(CURL CONFIG REQUIRED)
find_package(httplib CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(ZLIB REQUIRED)
find_package(spdlog CONFIG REQUIRED)

if(HENYALI_BUILD_DESKTOP AND WIN32)
    find_package(unofficial-webview2 CONFIG REQUIRED)
    find_package(WIL CONFIG REQUIRED)
endif()

# Core library
add_subdirectory(libs/vault_core)

# Applications
if(HENYALI_BUILD_SERVER)
    add_subdirectory(apps/server-linux)
endif()

if(HENYALI_BUILD_DESKTOP AND WIN32)
    add_subdirectory(apps/desktop-win)
endif()

# Tests
if(HENYALI_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 3 CONFIG REQUIRED)
    add_subdirectory(tests/cpp)
endif()

# Fuzzers
if(HENYALI_BUILD_FUZZERS AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_subdirectory(tests/fuzz)
endif()

# Install & CPack packaging
include(GNUInstallDirs)

set(HENYALI_WEB_DIST_DIR "${CMAKE_SOURCE_DIR}/web/dist" CACHE PATH "Path to built Vue 3 SPA dist/")

if(HENYALI_BUILD_SERVER)
    install(TARGETS henyali-server RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    if(EXISTS "${HENYALI_WEB_DIST_DIR}/index.html")
        install(DIRECTORY "${HENYALI_WEB_DIST_DIR}/"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/henyali/web"
        )
    endif()
endif()

if(HENYALI_BUILD_DESKTOP AND WIN32)
    install(TARGETS henyali-desktop RUNTIME DESTINATION .)
    if(EXISTS "${HENYALI_WEB_DIST_DIR}/index.html")
        install(DIRECTORY "${HENYALI_WEB_DIST_DIR}/" DESTINATION "assets")
    endif()
    # Install runtime DLLs next to executables at install/CPack time (excluding CMakeFiles dirs)
    install(DIRECTORY "${CMAKE_BINARY_DIR}/apps/desktop-win/"
        DESTINATION .
        FILES_MATCHING
        PATTERN "*.dll"
        PATTERN "CMakeFiles" EXCLUDE
        PATTERN "assets" EXCLUDE
    )
endif()

if(HENYALI_BUILD_SERVER AND WIN32)
    install(DIRECTORY "${CMAKE_BINARY_DIR}/apps/server-linux/"
        DESTINATION ${CMAKE_INSTALL_BINDIR}
        FILES_MATCHING
        PATTERN "*.dll"
        PATTERN "CMakeFiles" EXCLUDE
    )
endif()

set(CPACK_PACKAGE_NAME "henyali")
set(CPACK_PACKAGE_VENDOR "Henyali")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Enterprise Zero-Knowledge Encrypted Key-Value & Note Vault")
set(CPACK_PACKAGE_CONTACT "security@henyali.local")

if(WIN32)
    set(CPACK_GENERATOR "ZIP")
    set(CPACK_PACKAGE_FILE_NAME "henyali-${PROJECT_VERSION}-windows-x64")
else()
    set(CPACK_GENERATOR "DEB;TGZ")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Henyali Maintainers <security@henyali.local>")
    set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
    set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    if(EXISTS "${CMAKE_SOURCE_DIR}/packaging/debian/postinst")
        set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${CMAKE_SOURCE_DIR}/packaging/debian/postinst")
    endif()
    install(FILES "${CMAKE_SOURCE_DIR}/packaging/debian/henyali-server.service"
        DESTINATION "/lib/systemd/system"
        OPTIONAL
    )
    install(FILES
        "${CMAKE_SOURCE_DIR}/packaging/debian/Caddyfile.example"
        "${CMAKE_SOURCE_DIR}/packaging/debian/nginx-henyali.conf.example"
        DESTINATION "${CMAKE_INSTALL_DOCDIR}/examples"
        OPTIONAL
    )
endif()

include(CPack)
