// SPDX-License-Identifier: GPL-3.0-or-later

#include "net/HttpGet.h"

#include <curl/curl.h>

#include <algorithm>
#include <cctype>

namespace zarescope::net {

namespace {

constexpr long kTimeoutSeconds = 20;

struct Sink {
    std::string body;
    size_t maxBytes = 0;
};

size_t collect(char* data, size_t size, size_t count, void* user) {
    auto* sink = static_cast<Sink*>(user);
    const size_t bytes = size * count;
    if (sink->body.size() + bytes > sink->maxBytes) {
        return 0;  // refuse oversized answers: libcurl stops with a write error
    }
    sink->body.append(data, bytes);
    return bytes;
}

}  // namespace

namespace {

struct Request {
    const std::string& url;
    const std::string& userAgent;
    size_t maxBytes;
    Scheme scheme;
    // For a POST: the body and its type; empty contentType = GET.
    const std::string* body = nullptr;
    std::string contentType;
    // For a conditional GET: the validators (either may be empty), and where
    // the answer's headers go. 304 then counts as an answer.
    HttpAnswer* answer = nullptr;
    std::string ifNoneMatch;
    std::string ifModifiedSince;
};

// Keeps the headers a cache needs. libcurl calls this once per header line,
// for every answer along the redirects: a new status line starts afresh.
size_t collectHeader(char* data, size_t size, size_t count, void* user) {
    auto* answer = static_cast<HttpAnswer*>(user);
    const size_t bytes = size * count;
    std::string line(data, bytes);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
        line.pop_back();
    }
    if (line.starts_with("HTTP/")) {
        *answer = HttpAnswer{};
        return bytes;
    }
    const auto colon = line.find(':');
    if (colon == std::string::npos) {
        return bytes;
    }
    std::string name = line.substr(0, colon);
    std::ranges::transform(name, name.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::string value = line.substr(colon + 1);
    value.erase(0, value.find_first_not_of(" \t"));
    if (name == "etag") {
        answer->etag = value;
    } else if (name == "last-modified") {
        answer->lastModified = value;
    } else if (name == "cache-control") {
        answer->cacheControl = value;
    } else if (name == "expires") {
        answer->expires = value;
    } else if (name == "date") {
        answer->date = value;
    }
    return bytes;
}

std::optional<std::string> perform(const Request& request, std::string& error) {
    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        error = "network unavailable";
        return std::nullopt;
    }
    Sink sink{.body = {}, .maxBytes = request.maxBytes};
    const char* protocols = request.scheme == Scheme::AllowFile   ? "https,file"
                            : request.scheme == Scheme::AllowHttp ? "http,https"
                                                                  : "https";
    curl_easy_setopt(curl, CURLOPT_URL, request.url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, request.userAgent.c_str());
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, kTimeoutSeconds);
    // A GET may follow up to 3 redirects. A POST never does: a 307/308
    // (or anyone on a plain-HTTP path) could otherwise send its body to
    // another host.
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, request.body == nullptr ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 3L);
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, protocols);
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR,
                     request.scheme == Scheme::AllowHttp ? "http,https" : "https");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, collect);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
    curl_slist* headers = nullptr;
    if (request.answer != nullptr) {
        curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, collectHeader);
        curl_easy_setopt(curl, CURLOPT_HEADERDATA, request.answer);
        if (!request.ifNoneMatch.empty()) {
            headers = curl_slist_append(headers, ("If-None-Match: " + request.ifNoneMatch).c_str());
        }
        if (!request.ifModifiedSince.empty()) {
            headers = curl_slist_append(headers,
                                        ("If-Modified-Since: " + request.ifModifiedSince).c_str());
        }
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    }
    if (request.body != nullptr) {
        headers = curl_slist_append(headers, ("Content-Type: " + request.contentType).c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request.body->c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE,
                         static_cast<curl_off_t>(request.body->size()));
    }
    const CURLcode result = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);
    if (result == CURLE_WRITE_ERROR) {
        error = "the answer is larger than " + std::to_string(request.maxBytes) + " bytes";
        return std::nullopt;
    }
    if (result != CURLE_OK) {
        error = curl_easy_strerror(result);
        return std::nullopt;
    }
    // A file:// read has no HTTP status (0); a web answer must be 200 (or
    // 304 to a conditional GET).
    if (request.answer != nullptr && status == 304) {
        request.answer->status = status;
        return std::string();
    }
    if (status != 200 && !(request.scheme == Scheme::AllowFile && status == 0)) {
        error = "the server answered HTTP " + std::to_string(status);
        return std::nullopt;
    }
    return std::move(sink.body);
}

}  // namespace

std::optional<std::string> httpGet(const std::string& url, const std::string& userAgent,
                                   size_t maxBytes, std::string& error, bool allowFile) {
    return perform(Request{.url = url,
                           .userAgent = userAgent,
                           .maxBytes = maxBytes,
                           .scheme = allowFile ? Scheme::AllowFile : Scheme::HttpsOnly},
                   error);
}

std::optional<std::string> httpPost(const std::string& url, const std::string& userAgent,
                                    const std::string& contentType, const std::string& body,
                                    size_t maxBytes, std::string& error, Scheme scheme) {
    return perform(Request{.url = url,
                           .userAgent = userAgent,
                           .maxBytes = maxBytes,
                           .scheme = scheme,
                           .body = &body,
                           .contentType = contentType},
                   error);
}

std::optional<HttpAnswer> httpGetConditional(const std::string& url, const std::string& userAgent,
                                             size_t maxBytes, const std::string& etag,
                                             const std::string& lastModified, std::string& error) {
    HttpAnswer answer;
    auto body = perform(Request{.url = url,
                                .userAgent = userAgent,
                                .maxBytes = maxBytes,
                                .scheme = Scheme::HttpsOnly,
                                .body = nullptr,
                                .contentType = {},
                                .answer = &answer,
                                .ifNoneMatch = etag,
                                .ifModifiedSince = lastModified},
                        error);
    if (!body) {
        return std::nullopt;
    }
    if (answer.status != 304) {
        answer.status = 200;
        answer.body = std::move(*body);
    }
    return answer;
}

}  // namespace zarescope::net
