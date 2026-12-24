add_executable(henyali-desktop WIN32
    src/main.cpp
    src/clipboard_guard.cpp
    src/desktop_prefs.cpp
    src/hotkey_manager.cpp
    src/ipc_dispatcher.cpp
    src/webview_host.cpp
    src/tray_icon.cpp
    src/app.rc
    src/app.manifest
)

target_include_directories(henyali-desktop PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(HENYALI_DEFAULT_GOOGLE_CLIENT_ID)
    target_compile_definitions(henyali-desktop PRIVATE
        HENYALI_DEFAULT_GOOGLE_CLIENT_ID="${HENYALI_DEFAULT_GOOGLE_CLIENT_ID}"
    )
endif()
if(HENYALI_DEFAULT_GOOGLE_CLIENT_SECRET)
    target_compile_definitions(henyali-desktop PRIVATE
        HENYALI_DEFAULT_GOOGLE_CLIENT_SECRET="${HENYALI_DEFAULT_GOOGLE_CLIENT_SECRET}"
    )
endif()
if(HENYALI_DEFAULT_CLOUD_AUTH_URL)
    target_compile_definitions(henyali-desktop PRIVATE
        HENYALI_DEFAULT_CLOUD_AUTH_URL="${HENYALI_DEFAULT_CLOUD_AUTH_URL}"
    )
endif()

target_link_libraries(henyali-desktop
    PRIVATE
        henyali_core
        unofficial::webview2::webview2
        WIL::WIL
        shell32
        ole32
        comctl32
        wtsapi32
        user32
        gdi32
        advapi32
        dwmapi
)

# Clean and copy compiled Vue 3 SPA assets next to henyali-desktop.exe (prevents stale chunks)
if(EXISTS "${CMAKE_SOURCE_DIR}/web/dist/index.html")
    add_custom_command(TARGET henyali-desktop POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_FILE_DIR:henyali-desktop>/assets"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/web/dist"
            "$<TARGET_FILE_DIR:henyali-desktop>/assets"
        COMMENT "Refreshing compiled Vue 3 SPA assets in henyali-desktop output directory"
    )
endif()
