#include "hub_security.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

namespace hub_security {
namespace {

bool contains_ignore_case(const char *text, const char *needle) {
    if (!text || !needle || !needle[0]) return false;
    const size_t needle_length = strlen(needle);
    for (const char *start = text; *start; ++start) {
        size_t i = 0;
        while (i < needle_length && start[i] &&
               tolower(static_cast<unsigned char>(start[i])) ==
                   tolower(static_cast<unsigned char>(needle[i]))) ++i;
        if (i == needle_length) return true;
    }
    return false;
}

bool safe_relative_path(const char *path) {
    if (!path || !path[0] || path[0] == '/' || strstr(path, "://") ||
        strstr(path, "..") || strchr(path, '\\') || strchr(path, '@')) return false;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(path); *p; ++p) {
        if (*p < 0x21 || *p == 0x7F) return false;
    }
    return true;
}

bool equals_ignore_case(const char *left, const char *right, size_t length) {
    if (!left || !right) return false;
    for (size_t i = 0; i < length; ++i) {
        if (!left[i] || !right[i] ||
            tolower(static_cast<unsigned char>(left[i])) !=
                tolower(static_cast<unsigned char>(right[i]))) return false;
    }
    return true;
}

bool exact_https_host(const char *url, const char *host) {
    static constexpr const char *PREFIX = "https://";
    if (!url || !host || strncmp(url, PREFIX, strlen(PREFIX)) != 0) return false;
    const char *authority = url + strlen(PREFIX);
    const size_t host_length = strlen(host);
    if (!equals_ignore_case(authority, host, host_length)) return false;
    const char next = authority[host_length];
    return next == '/' || next == '?' || next == '\0';
}

const char *github_origin(const char *url) {
    if (exact_https_host(url, "api.github.com")) return GITHUB_API_ORIGIN;
    if (exact_https_host(url, "release-assets.githubusercontent.com")) return GITHUB_ASSET_ORIGIN;
    return nullptr;
}

}  // namespace

bool allowed_https_url(const char *url) {
    if (!url) return false;
    const size_t origin_length = strlen(HTTPS_ORIGIN);
    return strncmp(url, HTTPS_ORIGIN, origin_length) == 0 &&
           (url[origin_length] == '/' || url[origin_length] == '\0');
}

bool package_url(const char *package_path, char *url, size_t url_size) {
    if (!url || !url_size) return false;
    url[0] = 0;
    if (!safe_relative_path(package_path)) return false;
    const int written = snprintf(url, url_size, "%s/%s", HTTPS_ORIGIN, package_path);
    return written > 0 && static_cast<size_t>(written) < url_size;
}

bool redirect_url(const char *location, char *url, size_t url_size) {
    if (!location || !url || !url_size) return false;
    url[0] = 0;
    if (allowed_https_url(location)) {
        const int written = snprintf(url, url_size, "%s", location);
        return written > 0 && static_cast<size_t>(written) < url_size;
    }
    if (location[0] != '/' || location[1] == '/') return false;
    if (strstr(location, "..") || strchr(location, '\\') || strchr(location, '@')) return false;
    const int written = snprintf(url, url_size, "%s%s", HTTPS_ORIGIN, location);
    return written > 0 && static_cast<size_t>(written) < url_size;
}

bool redirect_status(int http_code) {
    return http_code == 301 || http_code == 302 || http_code == 303 ||
           http_code == 307 || http_code == 308;
}

bool safe_firmware_filename(const char *package_path, char *filename, size_t filename_size) {
    if (!filename || !filename_size) return false;
    filename[0] = 0;
    if (!safe_relative_path(package_path)) return false;
    const char *base = strrchr(package_path, '/');
    base = base ? base + 1 : package_path;
    const size_t length = strlen(base);
    if (!length || length + 1 > filename_size || strstr(base, "..") ||
        strchr(base, '/') || strchr(base, '\\') || strchr(base, ':') ||
        strchr(base, '?') || strchr(base, '#') || strchr(base, '%') ||
        strchr(base, '@')) return false;
    if (length < 5 || strcasecmp(base + length - 5, ".fwsc") != 0) return false;
    snprintf(filename, filename_size, "%s", base);
    return true;
}

bool valid_github_repository(const char *repository) {
    if (!repository || !repository[0] || strlen(repository) > 96) return false;
    const char *slash = strchr(repository, '/');
    if (!slash || slash == repository || !slash[1] || strchr(slash + 1, '/')) return false;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(repository); *p; ++p) {
        if (*p == '/') continue;
        if (!isalnum(*p) && *p != '-' && *p != '_' && *p != '.') return false;
    }
    return true;
}

bool github_asset_api_url(const char *repository, uint64_t asset_id,
                          char *url, size_t url_size) {
    if (!url || !url_size) return false;
    url[0] = 0;
    if (!valid_github_repository(repository) || !asset_id) return false;
    const int written = snprintf(url, url_size, "%s/repos/%s/releases/assets/%llu",
                                 GITHUB_API_ORIGIN, repository,
                                 static_cast<unsigned long long>(asset_id));
    return written > 0 && static_cast<size_t>(written) < url_size;
}

bool allowed_github_url(const char *url) {
    if (!github_origin(url) || strchr(url, '#') || strchr(url, '\\')) return false;
    const char *authority = url + strlen("https://");
    const char *end = strpbrk(authority, "/?");
    if (!end) end = authority + strlen(authority);
    for (const char *p = authority; p < end; ++p)
        if (*p == '@' || *p == ':') return false;
    return true;
}

bool github_redirect_url(const char *current_url, const char *location,
                         char *url, size_t url_size) {
    if (!current_url || !location || !url || !url_size || url_size > MAX_GITHUB_URL + 1) return false;
    url[0] = 0;
    const size_t location_length = strlen(location);
    if (!location_length || location_length >= url_size || location_length > MAX_GITHUB_URL) return false;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(location); *p; ++p)
        if (*p < 0x21 || *p == 0x7F || *p == '\\') return false;
    if (allowed_github_url(location)) {
        snprintf(url, url_size, "%s", location);
        return true;
    }
    if (location[0] != '/' || location[1] == '/' || strstr(location, "..") || strchr(location, '#'))
        return false;
    const char *origin = github_origin(current_url);
    if (!origin) return false;
    const int written = snprintf(url, url_size, "%s%s", origin, location);
    return written > 0 && static_cast<size_t>(written) < url_size && allowed_github_url(url);
}

AcquisitionDecision acquisition_decision(bool cache_valid, const char *repository,
                                         bool asset_present, bool asset_valid,
                                         uint64_t asset_id) {
    if (cache_valid) return ACQUIRE_USE_CACHE;
    return valid_github_repository(repository) && asset_present && asset_valid && asset_id
               ? ACQUIRE_GITHUB
               : ACQUIRE_ORIGIN_UNAVAILABLE;
}

GithubResponse github_response(int http_code, const char *rate_limit_remaining) {
    if (http_code == 200) return GITHUB_RESPONSE_BINARY;
    if (http_code == 404 || http_code == 410) return GITHUB_RESPONSE_UNAVAILABLE;
    if (http_code == 429 ||
        (http_code == 403 && rate_limit_remaining && strcmp(rate_limit_remaining, "0") == 0))
        return GITHUB_RESPONSE_RATE_LIMITED;
    if (http_code == 403) return GITHUB_RESPONSE_REFUSED;
    return GITHUB_RESPONSE_OTHER;
}

bool certificate_error(int ssl_code, const char *ssl_message) {
    if (!ssl_code) return false;
    // MBEDTLS_ERR_X509_CERT_VERIFY_FAILED, even if the error text is absent.
    if (ssl_code == -0x2700) return true;
    return contains_ignore_case(ssl_message, "certificate") ||
           contains_ignore_case(ssl_message, "x509") ||
           contains_ignore_case(ssl_message, "verify");
}

bool memory_error(int http_code, const char *ssl_message) {
    return http_code == -8 || contains_ignore_case(ssl_message, "alloc") ||
           contains_ignore_case(ssl_message, "memory");
}

bool retry_firmware_get(int http_code, int ssl_code, const char *ssl_message,
                        bool retry_available) {
    return retry_available && http_code < 0 &&
           http_code != GITHUB_GET_UNSAFE_REDIRECT &&
           http_code != GITHUB_GET_REDIRECT_LIMIT &&
           !certificate_error(ssl_code, ssl_message);
}

}  // namespace hub_security