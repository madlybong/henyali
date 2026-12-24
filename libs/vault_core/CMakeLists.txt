add_library(henyali_core STATIC
    src/crypto/secure_buffer.cpp
    src/crypto/primitives.cpp
    src/crypto/vault_envelope.cpp
    src/storage/atomic_file_store.cpp
    src/model/vault_document.cpp
    src/merge/three_way_merge.cpp
    src/sync/curl_http_client.cpp
    src/sync/google_oauth.cpp
    src/sync/cloud_auth_broker.cpp
    src/sync/token_store.cpp
    src/sync/google_drive_appdata.cpp
    src/sync/sync_coordinator.cpp
)

target_include_directories(henyali_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(henyali_core
    PUBLIC
        henyali_warnings
        OpenSSL::Crypto
        OpenSSL::SSL
        CURL::libcurl
        httplib::httplib
        nlohmann_json::nlohmann_json
        ZLIB::ZLIB
        spdlog::spdlog
)

if(WIN32)
    target_link_libraries(henyali_core PUBLIC ws2_32 crypt32 bcrypt)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(henyali_core PUBLIC Threads::Threads)
endif()
