// SPDX-License-Identifier: GPL-3.0-or-later
//
// httpGet / httpPost: one HTTP request with libcurl, for the few small
// answers Zarescope asks for (satellite orbits from CelesTrak, the version
// file on zarescope.eu, the online services). Blocking: call them from a
// worker thread, never the UI's.
//
// Every request names the app in its User-Agent and carries nothing else
// about the user beyond what the caller puts in the body. Answers larger
// than `maxBytes` are refused, so a wrong or hostile server can't fill the
// memory. A GET follows redirects (at most 3); a POST never does, so its
// body can't be sent somewhere else.
//
// HTTPS only, with one exception: the flight-route lookup at adsb.im, whose
// operator asks for plain HTTP (docs/DECISIONS.md, 2026-12-10). That caller
// passes Scheme::AllowHttp; nothing else does.

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace zarescope::net {

enum class Scheme : uint8_t {
    HttpsOnly,
    AllowFile,  // also file://, for tests and development (ZARESCOPE_UPDATE_URL)
    AllowHttp,  // also plain http://
};

// The body of a 200 answer, or std::nullopt with `error` saying why not
// ("Couldn't resolve host name", "the server answered HTTP 503", …).
// `allowFile` also accepts file:// URLs.
std::optional<std::string> httpGet(const std::string& url, const std::string& userAgent,
                                   size_t maxBytes, std::string& error, bool allowFile = false);

// A POST of `body` (sent as `contentType`); the answer as for httpGet.
std::optional<std::string> httpPost(const std::string& url, const std::string& userAgent,
                                    const std::string& contentType, const std::string& body,
                                    size_t maxBytes, std::string& error,
                                    Scheme scheme = Scheme::HttpsOnly);

// A GET that may answer "not modified": sends If-None-Match and
// If-Modified-Since when given (RFC 9110 §13), and returns the status (200 or
// 304), the body and the headers a cache needs. HTTPS only. Any other status
// is a failure, as for httpGet.
struct HttpAnswer {
    long status = 0;
    std::string body;
    std::string etag;
    std::string lastModified;
    std::string cacheControl;
    std::string expires;
    std::string date;
};
std::optional<HttpAnswer> httpGetConditional(const std::string& url, const std::string& userAgent,
                                             size_t maxBytes, const std::string& etag,
                                             const std::string& lastModified, std::string& error);

}  // namespace zarescope::net
