#include "hub_security.h"

#include <stdio.h>
#include <string.h>

namespace {
int passed;
int failed;
#define CHECK(value) do { if (!(value)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #value); return false; } } while (0)

bool accepts_only_authenticated_hub_urls() {
    CHECK(hub_security::allowed_https_url("https://thefirmwarehub.com/catalog.json"));
    CHECK(!hub_security::allowed_https_url("http://thefirmwarehub.com/catalog.json"));
    CHECK(!hub_security::allowed_https_url("https://thefirmwarehub.com.evil.test/catalog.json"));
    CHECK(!hub_security::allowed_https_url("https://user@thefirmwarehub.com/catalog.json"));
    return true;
}

bool constructs_only_safe_package_urls() {
    char url[160];
    CHECK(hub_security::package_url("fw/shrub.fwsc", url, sizeof url));
    CHECK(strcmp(url, "https://thefirmwarehub.com/fw/shrub.fwsc") == 0);
    CHECK(!hub_security::package_url("https://example.test/shrub.fwsc", url, sizeof url));
    CHECK(!hub_security::package_url("../private.fwsc", url, sizeof url));
    CHECK(!hub_security::package_url("/fw/shrub.fwsc", url, sizeof url));
    return true;
}

bool restricts_redirects_to_https_hub() {
    char url[192];
    CHECK(hub_security::redirect_url("/fw/shrub.fwsc", url, sizeof url));
    CHECK(strcmp(url, "https://thefirmwarehub.com/fw/shrub.fwsc") == 0);
    CHECK(hub_security::redirect_url("https://thefirmwarehub.com/fw/shrub.fwsc", url, sizeof url));
    CHECK(!hub_security::redirect_url("http://thefirmwarehub.com/fw/shrub.fwsc", url, sizeof url));
    CHECK(!hub_security::redirect_url("https://example.test/fw/shrub.fwsc", url, sizeof url));
    CHECK(!hub_security::redirect_url("//example.test/fw/shrub.fwsc", url, sizeof url));
    CHECK(hub_security::redirect_status(301));
    CHECK(hub_security::redirect_status(308));
    CHECK(!hub_security::redirect_status(200));
    CHECK(hub_security::MAX_REDIRECTS == 3);
    return true;
}

bool constructs_and_restricts_github_asset_requests() {
    char url[256];
    CHECK(hub_security::valid_github_repository("mikejohnsonbeats/OG-Synth-source"));
    CHECK(!hub_security::valid_github_repository("owner"));
    CHECK(!hub_security::valid_github_repository("owner/repo/extra"));
    CHECK(!hub_security::valid_github_repository("owner/repo?ref=bad"));
    CHECK(hub_security::github_asset_api_url("mikejohnsonbeats/OG-Synth-source",
                                             870609443ULL, url, sizeof url));
    CHECK(strcmp(url, "https://api.github.com/repos/mikejohnsonbeats/OG-Synth-source/releases/assets/870609443") == 0);
    CHECK(hub_security::allowed_github_url(url));
    CHECK(!hub_security::allowed_github_url("https://api.github.com:443/repos/o/r/releases/assets/1"));
    CHECK(!hub_security::allowed_github_url("https://user@api.github.com/repos/o/r/releases/assets/1"));
    CHECK(!hub_security::allowed_github_url("https://api.github.com.evil.test/repos/o/r/releases/assets/1"));
    CHECK(!hub_security::allowed_github_url("http://api.github.com/repos/o/r/releases/assets/1"));
    return true;
}

bool permits_only_bounded_github_redirects() {
    char url[hub_security::MAX_GITHUB_URL + 1];
    const char *api = "https://api.github.com/repos/o/r/releases/assets/1";
    const char *asset = "https://release-assets.githubusercontent.com/github-production-release-asset/1/file.fwsc?sp=r&sig=secret%2Bvalue&se=2026-12-13T12%3A00%3A00Z";
    CHECK(hub_security::github_redirect_url(api, asset, url, sizeof url));
    CHECK(strcmp(url, asset) == 0);
    CHECK(hub_security::github_redirect_url(asset, "/github-production-release-asset/1/next.fwsc?sig=a@b",
                                             url, sizeof url));
    CHECK(strstr(url, "?sig=a@b") != nullptr);
    CHECK(!hub_security::github_redirect_url(api, "http://release-assets.githubusercontent.com/file", url, sizeof url));
    CHECK(!hub_security::github_redirect_url(api, "https://objects.githubusercontent.com/file", url, sizeof url));
    CHECK(!hub_security::github_redirect_url(api, "https://release-assets.githubusercontent.com:443/file", url, sizeof url));
    CHECK(!hub_security::github_redirect_url(api, "//release-assets.githubusercontent.com/file", url, sizeof url));
    CHECK(!hub_security::github_redirect_url(api, "/../private", url, sizeof url));
    return true;
}

bool selects_cache_before_network_and_classifies_statuses() {
    CHECK(hub_security::acquisition_decision(true, "", false, false, 0) ==
          hub_security::ACQUIRE_USE_CACHE);
    CHECK(hub_security::acquisition_decision(false, "owner/repo", true, true, 42) ==
          hub_security::ACQUIRE_GITHUB);
    CHECK(hub_security::acquisition_decision(false, "owner/repo", true, false, 42) ==
          hub_security::ACQUIRE_ORIGIN_UNAVAILABLE);
    CHECK(hub_security::acquisition_decision(false, "", false, false, 0) ==
          hub_security::ACQUIRE_ORIGIN_UNAVAILABLE);
    CHECK(hub_security::github_response(200, nullptr) == hub_security::GITHUB_RESPONSE_BINARY);
    CHECK(hub_security::github_response(404, nullptr) == hub_security::GITHUB_RESPONSE_UNAVAILABLE);
    CHECK(hub_security::github_response(410, nullptr) == hub_security::GITHUB_RESPONSE_UNAVAILABLE);
    CHECK(hub_security::github_response(403, "0") == hub_security::GITHUB_RESPONSE_RATE_LIMITED);
    CHECK(hub_security::github_response(429, nullptr) == hub_security::GITHUB_RESPONSE_RATE_LIMITED);
    CHECK(hub_security::github_response(403, "12") == hub_security::GITHUB_RESPONSE_REFUSED);
    return true;
}

bool accepts_only_safe_fwsc_basenames() {
    char filename[88];
    CHECK(hub_security::safe_firmware_filename("fw/shrub-1.0.fwsc", filename, sizeof filename));
    CHECK(strcmp(filename, "shrub-1.0.fwsc") == 0);
    CHECK(hub_security::safe_firmware_filename("ogs-3.1.0.FWSC", filename, sizeof filename));
    CHECK(!hub_security::safe_firmware_filename("fw/not-firmware.bin", filename, sizeof filename));
    CHECK(!hub_security::safe_firmware_filename("../private.fwsc", filename, sizeof filename));
    CHECK(!hub_security::safe_firmware_filename("fw/file.fwsc?sig=secret", filename, sizeof filename));
    return true;
}

bool classifies_tls_failures_without_overclaiming() {
    CHECK(hub_security::certificate_error(-9984, "X509 certificate verification failed"));
    CHECK(hub_security::certificate_error(-9984, ""));
    CHECK(!hub_security::certificate_error(-1, "Connection reset"));
    CHECK(hub_security::memory_error(-8, ""));
    CHECK(hub_security::memory_error(-1, "Memory allocation failed"));
    CHECK(!hub_security::memory_error(-1, "Connection reset"));
    return true;
}

bool retries_only_pretransfer_transport_failures_once() {
    using hub_security::retry_firmware_get;
    CHECK(retry_firmware_get(-1, -32512, "SSL - Memory allocation failed", true));
    CHECK(retry_firmware_get(-8, 0, "", true));
    CHECK(retry_firmware_get(-1, 0, "", true));
    CHECK(!retry_firmware_get(-1, -32512, "SSL - Memory allocation failed", false));
    CHECK(!retry_firmware_get(-1, -9984, "", true));
    CHECK(!retry_firmware_get(-1, -1, "Certificate verification failed", true));
    CHECK(!retry_firmware_get(hub_security::GITHUB_GET_UNSAFE_REDIRECT, 0, "", true));
    CHECK(!retry_firmware_get(hub_security::GITHUB_GET_REDIRECT_LIMIT, 0, "", true));
    CHECK(!retry_firmware_get(403, 0, "", true));
    CHECK(!retry_firmware_get(429, 0, "", true));
    CHECK(!retry_firmware_get(404, 0, "", true));
    CHECK(!retry_firmware_get(200, 0, "", true));
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else ++failed;
}
}  // namespace

int main() {
    run("authenticated Hub URLs", accepts_only_authenticated_hub_urls);
    run("safe package URLs", constructs_only_safe_package_urls);
    run("HTTPS-only bounded redirects", restricts_redirects_to_https_hub);
    run("GitHub asset API requests", constructs_and_restricts_github_asset_requests);
    run("bounded GitHub redirects", permits_only_bounded_github_redirects);
    run("cache-first and GitHub status policy", selects_cache_before_network_and_classifies_statuses);
    run("safe firmware basenames", accepts_only_safe_fwsc_basenames);
    run("TLS failure classification", classifies_tls_failures_without_overclaiming);
    run("Bounded pre-transfer GET retry policy", retries_only_pretransfer_transport_failures_once);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}