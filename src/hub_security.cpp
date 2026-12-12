#include "hub_security.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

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

bool certificate_error(int ssl_code, const char *ssl_message) {
    if (!ssl_code) return false;
    return contains_ignore_case(ssl_message, "certificate") ||
           contains_ignore_case(ssl_message, "x509") ||
           contains_ignore_case(ssl_message, "verify");
}

bool memory_error(int http_code, const char *ssl_message) {
    return http_code == -8 || contains_ignore_case(ssl_message, "alloc") ||
           contains_ignore_case(ssl_message, "memory");
}

}  // namespace hub_security