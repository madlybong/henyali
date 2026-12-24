#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace henyali::sync {

struct HttpRequest {
    std::string method = "GET";
    std::string url;
    std::map<std::string, std::string> headers;
    std::vector<uint8_t> body;
    long timeout_seconds = 30;
};

struct HttpResponse {
    long status_code = 0;
    std::map<std::string, std::string> headers; // lower-cased header names
    std::vector<uint8_t> body;
    std::string error;

    [[nodiscard]] bool ok() const noexcept { return status_code >= 200 && status_code < 300; }
    [[nodiscard]] std::string header(const std::string& lower_name) const;
    [[nodiscard]] std::string body_string() const;
};

/// Abstract HTTP client interface enabling mock/unit testing and real TLS transport.
class IHttpClient {
public:
    virtual ~IHttpClient() = default;
    [[nodiscard]] virtual HttpResponse send(const HttpRequest& request) = 0;
};

/// Production libcurl-backed HTTPS client with strict TLS certificate verification.
class CurlHttpClient final : public IHttpClient {
public:
    CurlHttpClient();
    ~CurlHttpClient() override;

    CurlHttpClient(const CurlHttpClient&) = delete;
    CurlHttpClient& operator=(const CurlHttpClient&) = delete;

    [[nodiscard]] HttpResponse send(const HttpRequest& request) override;
};

/// RFC 3986 percent-encoding for OAuth/query parameters.
[[nodiscard]] std::string url_encode(const std::string& value);
[[nodiscard]] std::string build_form_urlencoded(
    const std::vector<std::pair<std::string, std::string>>& params);

} // namespace henyali::sync
