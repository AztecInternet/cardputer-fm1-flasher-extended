#pragma once

#include <stddef.h>
#include <stdint.h>

namespace hub_security {

static constexpr const char *HTTPS_ORIGIN = "https://thefirmwarehub.com";
static constexpr const char *GITHUB_API_ORIGIN = "https://api.github.com";
static constexpr const char *GITHUB_ASSET_ORIGIN = "https://release-assets.githubusercontent.com";
static constexpr uint8_t MAX_REDIRECTS = 3;
static constexpr size_t MAX_GITHUB_URL = 2048;

enum AcquisitionDecision : uint8_t {
    ACQUIRE_USE_CACHE = 0,
    ACQUIRE_GITHUB,
    ACQUIRE_ORIGIN_UNAVAILABLE,
};

enum GithubResponse : uint8_t {
    GITHUB_RESPONSE_BINARY = 0,
    GITHUB_RESPONSE_UNAVAILABLE,
    GITHUB_RESPONSE_RATE_LIMITED,
    GITHUB_RESPONSE_REFUSED,
    GITHUB_RESPONSE_OTHER,
};

bool allowed_https_url(const char *url);
bool package_url(const char *package_path, char *url, size_t url_size);
bool redirect_url(const char *location, char *url, size_t url_size);
bool redirect_status(int http_code);
bool safe_firmware_filename(const char *package_path, char *filename, size_t filename_size);
bool valid_github_repository(const char *repository);
bool github_asset_api_url(const char *repository, uint64_t asset_id,
                          char *url, size_t url_size);
bool allowed_github_url(const char *url);
bool github_redirect_url(const char *current_url, const char *location,
                         char *url, size_t url_size);
AcquisitionDecision acquisition_decision(bool cache_valid, const char *repository,
                                         bool asset_present, bool asset_valid,
                                         uint64_t asset_id);
GithubResponse github_response(int http_code, const char *rate_limit_remaining);
bool certificate_error(int ssl_code, const char *ssl_message);
bool memory_error(int http_code, const char *ssl_message);

}  // namespace hub_security