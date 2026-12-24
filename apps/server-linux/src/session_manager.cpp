#include "session_manager.hpp"

#include "henyali/crypto/primitives.hpp"

#include <chrono>

namespace henyali::server {

namespace {

int64_t now_unix() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

} // namespace

SessionManager::SessionManager(int session_ttl_seconds) : ttl_seconds_(session_ttl_seconds) {}

void SessionManager::prune_locked(int64_t now) {
    for (auto it = pending_.begin(); it != pending_.end();) {
        if (it->second.expires_at_unix <= now) {
            it = pending_.erase(it);
        } else {
            ++it;
        }
    }
    for (auto it = sessions_.begin(); it != sessions_.end();) {
        if (it->second.expires_at_unix <= now) {
            it = sessions_.erase(it);
        } else {
            ++it;
        }
    }
}

std::string SessionManager::create_pending_auth(const sync::PkceChallenge& pkce,
                                                const std::string& redirect_uri) {
    std::lock_guard<std::mutex> lock(mu_);
    const int64_t now = now_unix();
    prune_locked(now);
    pending_[pkce.state] = PendingAuthState{
        .pkce = pkce,
        .redirect_uri = redirect_uri,
        .expires_at_unix = now + 600, // 10 min OAuth login window
    };
    return pkce.state;
}

std::optional<PendingAuthState> SessionManager::consume_pending_auth(const std::string& state) {
    std::lock_guard<std::mutex> lock(mu_);
    const int64_t now = now_unix();
    prune_locked(now);
    const auto it = pending_.find(state);
    if (it == pending_.end()) {
        return std::nullopt;
    }
    PendingAuthState val = it->second;
    pending_.erase(it);
    return val;
}

std::string SessionManager::create_session(const sync::GoogleUserInfo& user) {
    std::lock_guard<std::mutex> lock(mu_);
    const int64_t now = now_unix();
    prune_locked(now);
    const std::string sid = crypto::base64url_encode(crypto::random_bytes(32));
    sessions_[sid] = SessionRecord{
        .session_id = sid,
        .user = user,
        .expires_at_unix = now + ttl_seconds_,
    };
    return sid;
}

std::optional<SessionRecord> SessionManager::get_session(const std::string& session_id) {
    if (session_id.empty()) {
        return std::nullopt;
    }
    std::lock_guard<std::mutex> lock(mu_);
    const int64_t now = now_unix();
    prune_locked(now);
    const auto it = sessions_.find(session_id);
    if (it == sessions_.end()) {
        return std::nullopt;
    }
    // Slide expiration slightly on active usage
    it->second.expires_at_unix = now + ttl_seconds_;
    return it->second;
}

void SessionManager::destroy_session(const std::string& session_id) {
    std::lock_guard<std::mutex> lock(mu_);
    sessions_.erase(session_id);
}

} // namespace henyali::server
