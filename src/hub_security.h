#pragma once

#include <stddef.h>
#include <stdint.h>

namespace hub_security {

static constexpr const char *HTTPS_ORIGIN = "https://thefirmwarehub.com";
static constexpr uint8_t MAX_REDIRECTS = 3;

bool allowed_https_url(const char *url);
bool package_url(const char *package_path, char *url, size_t url_size);
bool redirect_url(const char *location, char *url, size_t url_size);
bool redirect_status(int http_code);
bool certificate_error(int ssl_code, const char *ssl_message);
bool memory_error(int http_code, const char *ssl_message);

}  // namespace hub_security