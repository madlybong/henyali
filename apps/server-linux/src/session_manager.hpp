#pragma once

#include "henyali/sync/google_oauth.hpp"

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace henyali::server {

struct PendingAuthState {
    sync::PkceChallenge pkce;
    std::string redirect_uri;
    int64_t expires_at_unix = 0;
};

struct SessionRecord {
    std::string session_id;
    sync::GoogleUserInfo user;
    int64_t expires_at_unix = 0;
};

class SessionManager {
public:
    explicit SessionManager(int session_ttl_seconds = 86400);

    [[nodiscard]] std::string create_pending_auth(const sync::PkceChallenge& pkce,
                                                  const std::string& redirect_uri);
    [[nodiscard]] std::optional<PendingAuthState> consume_pending_auth(const std::string& state);

    [[nodiscard]] std::string create_session(const sync::GoogleUserInfo& user);
    [[nodiscard]] std::optional<SessionRecord> get_session(const std::string& session_id);
    void destroy_session(const std::string& session_id);

private:
    void prune_locked(int64_t now);

    int ttl_seconds_;
    std::mutex mu_;
    std::unordered_map<std::string, PendingAuthState> pending_;
    std::unordered_map<std::string, SessionRecord> sessions_;
};

} // namespace henyali::server
