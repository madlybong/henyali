add_executable(henyali-server
    src/main.cpp
    src/config.cpp
    src/session_manager.cpp
    src/server_app.cpp
    src/process_hardening.cpp
)

target_include_directories(henyali-server PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_link_libraries(henyali-server
    PRIVATE
        henyali_core
)
