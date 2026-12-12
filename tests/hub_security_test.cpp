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

bool classifies_tls_failures_without_overclaiming() {
    CHECK(hub_security::certificate_error(-9984, "X509 certificate verification failed"));
    CHECK(!hub_security::certificate_error(-1, "Connection reset"));
    CHECK(hub_security::memory_error(-8, ""));
    CHECK(hub_security::memory_error(-1, "Memory allocation failed"));
    CHECK(!hub_security::memory_error(-1, "Connection reset"));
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
    run("TLS failure classification", classifies_tls_failures_without_overclaiming);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}