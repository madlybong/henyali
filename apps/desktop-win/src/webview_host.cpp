#include "webview_host.hpp"

#include <shellapi.h>
#include <wrl.h>

using Microsoft::WRL::Callback;

namespace henyali::desktop {

namespace {

constexpr const wchar_t* kVirtualHost = L"henyali.app.local";
constexpr const wchar_t* kVirtualOrigin = L"https://henyali.app.local/";

std::wstring utf8_to_wide_wv(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string wide_to_utf8_wv(const wchar_t* w) {
    if (w == nullptr || *w == L'\0') return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return {};
    std::string out(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), n - 1, nullptr, nullptr);
    return out;
}

} // namespace

WebViewHost::WebViewHost(HWND hwnd,
                           std::filesystem::path assets_dir,
                           IpcDispatcher& dispatcher,
                           bool initial_dark)
    : hwnd_(hwnd),
      assets_dir_(std::move(assets_dir)),
      dispatcher_(dispatcher),
      initial_dark_(initial_dark) {
    worker_ = std::thread([this]() { worker_loop(); });
}

WebViewHost::~WebViewHost() {
    stop_worker();
}

void WebViewHost::stop_worker() {
    {
        std::lock_guard<std::mutex> lock(queue_mu_);
        stopping_ = true;
    }
    queue_cv_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
}

void WebViewHost::worker_loop() {
    while (true) {
        std::string msg;
        {
            std::unique_lock<std::mutex> lock(queue_mu_);
            queue_cv_.wait(lock, [this]() { return stopping_ || !queue_.empty(); });
            if (stopping_ && queue_.empty()) {
                return;
            }
            msg = std::move(queue_.front());
            queue_.pop();
        }
        std::string reply = dispatcher_.handle_message(msg);
        auto* heap_reply = new std::string(std::move(reply));
        if (PostMessageW(hwnd_, WM_HENYALI_ASYNC_MSG, 0, reinterpret_cast<LPARAM>(heap_reply)) == 0) {
            delete heap_reply;
        }
    }
}

bool WebViewHost::initialize() {
    wchar_t local_app_data[MAX_PATH]{};
    DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", local_app_data, MAX_PATH);
    std::wstring user_data = (len > 0)
                                 ? (std::wstring(local_app_data) + L"\\Henyali\\WebView2Data")
                                 : L"WebView2Data";

    const HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr,
        user_data.c_str(),
        nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                if (FAILED(result) || env == nullptr) {
                    MessageBoxW(
                        hwnd_,
                        L"Microsoft Edge WebView2 Runtime is required to run Henyali Desktop.\n"
                        L"Please install the Evergreen WebView2 Runtime from Microsoft.",
                        L"Henyali — Missing WebView2 Runtime",
                        MB_ICONERROR | MB_OK);
                    return result;
                }
                return env->CreateCoreWebView2Controller(
                    hwnd_,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [this](HRESULT c_res, ICoreWebView2Controller* controller) -> HRESULT {
                            if (FAILED(c_res) || controller == nullptr) {
                                return c_res;
                            }
                            controller_ = controller;
                            controller_->get_CoreWebView2(webview_.put());

                            // Eliminate WebView2 white flash on startup by matching system theme
                            if (auto ctrl2 = controller_.try_query<ICoreWebView2Controller2>()) {
                                const COREWEBVIEW2_COLOR bg = initial_dark_
                                                                  ? COREWEBVIEW2_COLOR{255, 17, 19, 23}
                                                                  : COREWEBVIEW2_COLOR{255, 250, 249, 247};
                                ctrl2->put_DefaultBackgroundColor(bg);
                            }

                            // Security hardening for Release builds
                            wil::com_ptr<ICoreWebView2Settings> settings;
                            if (SUCCEEDED(webview_->get_Settings(settings.put())) && settings) {
                                settings->put_IsStatusBarEnabled(FALSE);
                                settings->put_AreDefaultScriptDialogsEnabled(FALSE);
#ifdef NDEBUG
                                settings->put_AreDevToolsEnabled(FALSE);
                                settings->put_AreDefaultContextMenusEnabled(FALSE);
#endif
                            }

                            // Map clean HTTPS virtual origin to bundled Vue 3 SPA assets
                            if (auto wv3 = webview_.try_query<ICoreWebView2_3>()) {
                                wv3->SetVirtualHostNameToFolderMapping(
                                    kVirtualHost,
                                    assets_dir_.c_str(),
                                    COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW);
                            }

                            // Navigation guard: strictly block leaving https://henyali.app.local/
                            EventRegistrationToken nav_token{};
                            webview_->add_NavigationStarting(
                                Callback<ICoreWebView2NavigationStartingEventHandler>(
                                    [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                                        wil::unique_cotaskmem_string uri;
                                        if (SUCCEEDED(args->get_Uri(&uri)) && uri) {
                                            std::wstring u(uri.get());
                                            if (u.rfind(kVirtualOrigin, 0) != 0) {
                                                args->put_Cancel(TRUE);
                                            }
                                        }
                                        return S_OK;
                                    })
                                    .Get(),
                                &nav_token);

                            // Typed JSON-RPC IPC message bridge (with origin check).
                            // Dispatched onto background worker thread so Argon2id / OAuth / Drive sync
                            // never freeze the Win32 UI message loop.
                            EventRegistrationToken msg_token{};
                            webview_->add_WebMessageReceived(
                                Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                                    [this](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                                        wil::unique_cotaskmem_string source;
                                        if (FAILED(args->get_Source(&source)) || !source) {
                                            return S_OK;
                                        }
                                        const std::wstring src(source.get());
                                        if (src.rfind(kVirtualOrigin, 0) != 0) {
                                            return S_OK;
                                        }
                                        wil::unique_cotaskmem_string raw;
                                        if (SUCCEEDED(args->get_WebMessageAsJson(&raw)) && raw) {
                                            {
                                                std::lock_guard<std::mutex> lock(queue_mu_);
                                                if (!stopping_) {
                                                    queue_.push(wide_to_utf8_wv(raw.get()));
                                                }
                                            }
                                            queue_cv_.notify_one();
                                        }
                                        return S_OK;
                                    })
                                    .Get(),
                                &msg_token);

                            resize();
                            webview_->Navigate(L"https://henyali.app.local/index.html");
                            return S_OK;
                        })
                        .Get());
            })
            .Get());
    return SUCCEEDED(hr);
}

void WebViewHost::resize() {
    if (!controller_) {
        return;
    }
    RECT bounds{};
    GetClientRect(hwnd_, &bounds);
    controller_->put_Bounds(bounds);
}

void WebViewHost::post_json(const std::string& json_utf8) {
    if (!webview_) {
        return;
    }
    const std::wstring wide = utf8_to_wide_wv(json_utf8);
    webview_->PostWebMessageAsJson(wide.c_str());
}

} // namespace henyali::desktop
