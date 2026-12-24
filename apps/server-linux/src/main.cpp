#include "config.hpp"
#include "process_hardening.hpp"
#include "server_app.hpp"

#include <csignal>
#include <spdlog/spdlog.h>

namespace {
henyali::server::ServerApp* g_app = nullptr;

void handle_signal(int) {
    if (g_app != nullptr) {
        g_app->stop();
    }
}
} // namespace

int main(int argc, char* argv[]) {
    henyali::server::apply_process_hardening();

    auto cfg = henyali::server::ServerConfig::from_env_and_args(argc, argv);
    if (cfg.owner_google_email.empty()) {
        spdlog::warn("HENYALI_OWNER_GOOGLE_EMAIL not set; first successful Google sign-in will pin owner sub.");
    }

    henyali::server::ServerApp app(std::move(cfg));
    g_app = &app;
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);
    return app.bind_and_run();
}
