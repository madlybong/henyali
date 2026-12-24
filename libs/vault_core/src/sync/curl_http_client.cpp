#include "henyali/sync/http_client.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <curl/curl.h>
#include <mutex>

namespace henyali::sync {

namespace {

std::once_flag g_curl_init_flag;

std::string to_lower_str(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string trim_str(std::string s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

size_t write_body_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    const size_t total = size * nmemb;
    auto* out = static_cast<std::vector<uint8_t>*>(userdata);
    const auto* bytes = reinterpret_cast<const uint8_t*>(ptr);
    out->insert(out->end(), bytes, bytes + total);
    return total;
}

size_t write_header_cb(char* buffer, size_t size, size_t nitems, void* userdata) {
    const size_t total = size * nitems;
    auto* headers = static_cast<std::map<std::string, std::string>*>(userdata);
    std::string line(buffer, total);
    if (line.rfind("HTTP/", 0) == 0) {
        // Redirect or status line — reset headers for final response
        headers->clear();
        return total;
    }
    const auto colon = line.find(':');
    if (colon != std::string::npos) {
        std::string k = to_lower_str(trim_str(line.substr(0, colon)));
        std::string v = trim_str(line.substr(colon + 1));
        (*headers)[std::move(k)] = std::move(v);
    }
    return total;
}

struct UploadBuffer {
    const uint8_t* data = nullptr;
    size_t size = 0;
    size_t pos = 0;
};

size_t read_body_cb(char* dest, size_t size, size_t nmemb, void* userdata) {
    auto* buf = static_cast<UploadBuffer*>(userdata);
    const size_t max_bytes = size * nmemb;
    if (buf->pos >= buf->size) {
        return 0;
    }
    const size_t n = std::min(max_bytes, buf->size - buf->pos);
    std::memcpy(dest, buf->data + buf->pos, n);
    buf->pos += n;
    return n;
}

} // namespace

std::string HttpResponse::header(const std::string& lower_name) const {
    const auto it = headers.find(to_lower_str(lower_name));
    if (it == headers.end()) {
        return {};
    }
    return it->second;
}

std::string HttpResponse::body_string() const {
    return std::string(reinterpret_cast<const char*>(body.data()), body.size());
}

CurlHttpClient::CurlHttpClient() {
    std::call_once(g_curl_init_flag, []() { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

CurlHttpClient::~CurlHttpClient() = default;

HttpResponse CurlHttpClient::send(const HttpRequest& request) {
    HttpResponse response;
    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        response.error = "curl_easy_init failed";
        return response;
    }

    struct CurlGuard {
        CURL* c;
        curl_slist* hdrs = nullptr;
        ~CurlGuard() {
            if (hdrs != nullptr) {
                curl_slist_free_all(hdrs);
            }
            curl_easy_cleanup(c);
        }
    } guard{curl, nullptr};

    curl_easy_setopt(curl, CURLOPT_URL, request.url.c_str());
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, request.method.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, request.timeout_seconds);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Henyali-Vault/0.1");

    // Disable automatic Expect: 100-continue delays on large uploads
    guard.hdrs = curl_slist_append(guard.hdrs, "Expect:");
    for (const auto& [k, v] : request.headers) {
        std::string line = k + ": " + v;
        guard.hdrs = curl_slist_append(guard.hdrs, line.c_str());
    }
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, guard.hdrs);

    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_body_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, write_header_cb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &response.headers);

    UploadBuffer upload_buf{request.body.data(), request.body.size(), 0};
    if (!request.body.empty()) {
        curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
        curl_easy_setopt(curl, CURLOPT_READFUNCTION, read_body_cb);
        curl_easy_setopt(curl, CURLOPT_READDATA, &upload_buf);
        curl_easy_setopt(curl, CURLOPT_INFILESIZE_LARGE, static_cast<curl_off_t>(request.body.size()));
    } else if (request.method == "POST" || request.method == "PUT" || request.method == "PATCH") {
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, 0L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "");
    }

    const CURLcode res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        response.error = curl_easy_strerror(res);
        return response;
    }
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.status_code);
    return response;
}

std::string url_encode(const std::string& value) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(value.size() * 3);
    for (unsigned char c : value) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(kHex[(c >> 4) & 0x0FU]);
            out.push_back(kHex[c & 0x0FU]);
        }
    }
    return out;
}

std::string build_form_urlencoded(const std::vector<std::pair<std::string, std::string>>& params) {
    std::string out;
    for (size_t i = 0; i < params.size(); ++i) {
        if (i > 0) {
            out.push_back('&');
        }
        out += url_encode(params[i].first);
        out.push_back('=');
        out += url_encode(params[i].second);
    }
    return out;
}

} // namespace henyali::sync
