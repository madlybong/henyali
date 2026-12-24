add_executable(henyali_tests
    test_crypto.cpp
    test_merge.cpp
    test_google_sync.cpp
    test_server_e2e.cpp
)

target_include_directories(henyali_tests PRIVATE
    "${CMAKE_SOURCE_DIR}/apps/server-linux/src"
)

target_compile_definitions(henyali_tests PRIVATE
    HENYALI_VECTORS_DIR="${CMAKE_SOURCE_DIR}/tests/vectors"
    HENYALI_WEB_DIST_DIR="${CMAKE_SOURCE_DIR}/web/dist"
)

target_link_libraries(henyali_tests
    PRIVATE
        henyali_core
        Catch2::Catch2WithMain
)

# Link server sources directly for in-process E2E testing
target_sources(henyali_tests PRIVATE
    "${CMAKE_SOURCE_DIR}/apps/server-linux/src/config.cpp"
    "${CMAKE_SOURCE_DIR}/apps/server-linux/src/session_manager.cpp"
    "${CMAKE_SOURCE_DIR}/apps/server-linux/src/server_app.cpp"
    "${CMAKE_SOURCE_DIR}/apps/server-linux/src/process_hardening.cpp"
)

# Desktop IPC dispatcher tests (Windows only)
if(WIN32)
    target_sources(henyali_tests PRIVATE
        test_ipc_dispatcher.cpp
        test_cloud_broker.cpp
        "${CMAKE_SOURCE_DIR}/apps/desktop-win/src/ipc_dispatcher.cpp"
        "${CMAKE_SOURCE_DIR}/apps/desktop-win/src/clipboard_guard.cpp"
        "${CMAKE_SOURCE_DIR}/apps/desktop-win/src/desktop_prefs.cpp"
        "${CMAKE_SOURCE_DIR}/apps/desktop-win/src/hotkey_manager.cpp"
        "${CMAKE_SOURCE_DIR}/apps/desktop-win/src/tray_icon.cpp"
    )
    target_include_directories(henyali_tests PRIVATE
        "${CMAKE_SOURCE_DIR}/apps/desktop-win/src"
    )
    target_link_libraries(henyali_tests PRIVATE shell32 user32 advapi32)
endif()

include(Catch)
catch_discover_tests(henyali_tests)
