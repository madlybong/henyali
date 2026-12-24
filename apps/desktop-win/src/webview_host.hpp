#pragma once

#include "ipc_dispatcher.hpp"

#include <condition_variable>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <windows.h>
#include <wil/com.h>
#include <WebView2.h>

namespace henyali::desktop {

constexpr UINT WM_HENYALI_ASYNC_MSG = WM_APP + 20;
constexpr UINT WM_HENYALI_SET_THEME = WM_APP + 21;

class WebViewHost {
public:
    WebViewHost(HWND hwnd,
                std::filesystem::path assets_dir,
                IpcDispatcher& dispatcher,
                bool initial_dark = true);
    ~WebViewHost();

    WebViewHost(const WebViewHost&) = delete;
    WebViewHost& operator=(const WebViewHost&) = delete;

    bool initialize();
    void resize();
    void post_json(const std::string& json_utf8);
    void stop_worker();

private:
    void worker_loop();

    HWND hwnd_;
    std::filesystem::path assets_dir_;
    IpcDispatcher& dispatcher_;
    bool initial_dark_ = true;
    wil::com_ptr<ICoreWebView2Controller> controller_;
    wil::com_ptr<ICoreWebView2> webview_;

    std::mutex queue_mu_;
    std::condition_variable queue_cv_;
    std::queue<std::string> queue_;
    bool stopping_ = false;
    std::thread worker_;
};

} // namespace henyali::desktop
