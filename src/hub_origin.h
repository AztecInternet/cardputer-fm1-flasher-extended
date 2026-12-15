#pragma once

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "hub_catalog.h"
#include "hub_security.h"
#include "hub_release.h"

namespace hub_origin {

// Audited creator URLs, 15 December 2026. Every file matched the catalogue's
// exact size and SHA-256. Retain audited URLs for those packages; for later
// versions, use only bounded patterns derived from the same creator paths.
// The current catalogue digest always decides whether a download is accepted.
// FMDj and InfeKt-FM1 require their own installers; JIANT did not match.
struct Route {
    const char *repository;
    uint32_t size;
    const char *sha256;
    const char *url;
    bool release;
    const char *pattern;
    enum Pattern : uint8_t { FIXED, VERSION, VERSION_TWICE, RAINBOW, RELEASE_FILENAME } mode;
};

inline const Route *routes(size_t *count) {
    static constexpr Route entries[] = {
        // zp12 3.0
        {"zvenson/zp12", 612919u,
         "3e37b14b43566baf3e0bf18e31266a504b63ec3b1e4d127e1138c5ec9ed4a386",
         "https://raw.githubusercontent.com/zvenson/zp12/HEAD/docs/install/firmware/zp12-3.0.fwsc", false,
         "https://raw.githubusercontent.com/zvenson/zp12/HEAD/docs/install/firmware/zp12-%s.fwsc", Route::VERSION},
        // Rainbow Mode 1.1.5-rb9
        {"joshbartlettband-web/felucca-rainbow", 610086u,
         "2af991f9647e4e1d6f061431cb06885d709df18a0cf87c0414c0be013b769742",
         "https://github.com/joshbartlettband-web/felucca-rainbow/releases/download/rainbow-9/rainbow-mode-9.fwsc", true,
         "https://github.com/joshbartlettband-web/felucca-rainbow/releases/download/rainbow-%s/rainbow-mode-%s.fwsc", Route::RAINBOW},
        // winampFM Synth 0.12
        {"hericdk/winampFM", 610019u,
         "32a78b18132be64b83557886f9fc1c8c4419adb8932a2b8bc83bb5fb7e681b0b",
         "https://raw.githubusercontent.com/hericdk/winampFM/v0.12/release/winampfm-0.12.fwsc", false,
         "https://raw.githubusercontent.com/hericdk/winampFM/v%s/release/winampfm-%s.fwsc", Route::VERSION_TWICE},
        // TRIBE 0.3-beta
        {"apiel/fm1-tribe", 609680u,
         "daa953ea5c37a5612d6db6f508a86879a79214768acc79d6ae04f2e0b93b6f6b",
         "https://github.com/apiel/fm1-tribe/releases/download/v0.3-beta/tribe-0.3-beta.fwsc", true,
         "https://github.com/apiel/fm1-tribe/releases/download/v%s/tribe-%s.fwsc", Route::VERSION_TWICE},
        // CS-1 2026.10.22
        {"twochannels/CS-1", 610113u,
         "25179bef57f6136a36071647bbca6d6b82f718042d8ca6ccb5b13d1c9051110c",
         "https://raw.githubusercontent.com/twochannels/CS-1/main/web/site/firmware/cs1.fwsc", false,
         nullptr, Route::FIXED},
        // HYP-1 1.5.83
        {"RustyPawz/fm1-HYP1", 614938u,
         "554af37a017c55a01f0acf94b0b18b8c5a804075ac03a96100b8f21f3dc6dc1e",
         "https://rustypawz.github.io/fm1-HYP1/firmware/hyp1-1.5.83.fwsc", false,
         "https://rustypawz.github.io/fm1-HYP1/firmware/hyp1-%s.fwsc", Route::VERSION},
        // Tonitor 2026.12.03
        {"nzimas/tonitor", 610014u,
         "c5d8838dc39505be4948f5ce4583c734bbec5130912e59f3a83d91ad73d26f79",
         "https://raw.githubusercontent.com/nzimas/tonitor/main/docs/firmware/tonitor.fwsc", false,
         nullptr, Route::FIXED},
        // Bigorna 2026.12.03
        {"nzimas/bigorna", 610014u,
         "aaa7a424cb7ae6c8f1cd37b446bae80df1d9ef22caccaa78be905e2b591f5d3c",
         "https://raw.githubusercontent.com/nzimas/bigorna/main/docs/firmware/bigorna.fwsc", false,
         nullptr, Route::FIXED},
        // Vector37 0.3.2
        {"genkigenki/Vector37", 610019u,
         "4c9ff3c9ca0b874d98760497a4d80d7d4380aa3f187503f67e6fde6462a81a9a",
         "https://github.com/genkigenki/Vector37/releases/download/v0.3.2/vector37-fm1-0.3.2.fwsc", true,
         "https://github.com/genkigenki/Vector37/releases/download/v%s/vector37-fm1-%s.fwsc", Route::VERSION_TWICE},
        // Tuna 1.2-99d50fb
        {"delirioux/tuna", 610090u,
         "1e3fdda10a00d50bb1df6dc181be7f0a9872f6caf3fa8aa75c4b85d0f3ac066d",
         "https://delirioux.github.io/tuna/firmware/tuna-1.2-99d50fb.fwsc", false,
         "https://delirioux.github.io/tuna/firmware/tuna-%s.fwsc", Route::VERSION},
        // No Man Sky FM 0.9
        {"hericdk/nomanskyFM", 610052u,
         "3633c4ff4955ab107df2bec30919017ab40c02469d8e922f64f8b9963db623f0",
         "https://raw.githubusercontent.com/hericdk/nomanskyFM/main/firmware/nomanskyfm-0.9.fwsc", false,
         "https://raw.githubusercontent.com/hericdk/nomanskyFM/main/firmware/nomanskyfm-%s.fwsc", Route::VERSION},
        // MORPHEUS 1.0.0
        {"benbadio/morpheus-fm1", 610110u,
         "42c3c084c4effa457cb2839bd9196d39e943e4379e0b4bc69c4c2c76ef64a712",
         "https://benbadio.github.io/morpheus-fm1/firmware/morpheus.fwsc", false,
         nullptr, Route::FIXED},
        // Flyfish 1.1.1-fc4974e
        {"delirioux/flyfish", 610090u,
         "ba0908bce9dfa317e7364a8e6371b32f13d014d3c41562186d8476a8579b36db",
         "https://github.com/delirioux/flyfish/releases/download/v1.1.1/flyfish-1.1.1-9abe2e8.fwsc", true,
         "https://github.com/delirioux/flyfish/releases/download/v%s/%s", Route::RELEASE_FILENAME},
        // Carnac OS 0.9.6
        {"OwenKirby/carnac-os", 609680u,
         "6d81a8d1186fecc8c4e8be082c163f5cc3d2a3286b70f66e42b4b941e604f1b2",
         "https://github.com/OwenKirby/carnac-os/releases/download/v0.9.6/carnac-0.9.6.fwsc", true,
         "https://github.com/OwenKirby/carnac-os/releases/download/v%s/carnac-%s.fwsc", Route::VERSION_TWICE},
        // PT/FM 0.26
        {"hitosu/ptfm", 610019u,
         "91deae9e804c737e2e78ae88726dbd9e52ca40fc552ea87e3924d98a83681b2a",
         "https://raw.githubusercontent.com/hitosu/ptfm/v0.26/dist/firmware/ptfm.fwsc", false,
         "https://raw.githubusercontent.com/hitosu/ptfm/v%s/dist/firmware/ptfm.fwsc", Route::VERSION},
        // Daurade 1.0.1-01d6bd0
        {"delirioux/daurade", 610090u,
         "11c4ce13a13e3ee6cd7f3bf0bf47373c1f79b447fe9a57bdb5e476520f295118",
         "https://github.com/delirioux/daurade/releases/download/v1.0.1/daurade-1.0.1-0bf2076.fwsc", true,
         "https://github.com/delirioux/daurade/releases/download/v%s/%s", Route::RELEASE_FILENAME},
        // Sill 1.0.4-c5cfe9e
        {"delirioux/sill", 610090u,
         "e4ded606db54e7e0cdb0a45063e4f693444ad96d0e7923d02fec4aaef0d68cc3",
         "https://github.com/delirioux/sill/releases/download/v1.0.4/sill-1.0.4-beeebd6.fwsc", true,
         "https://github.com/delirioux/sill/releases/download/v%s/%s", Route::RELEASE_FILENAME},
        // PULHRA 1.5.1
        {"646timur-cell/pulhra_main", 610086u,
         "f2c1d0c5aa531f135cc8f27e33918e7efe0b464ec06dbe6d4122945104562497",
         "https://raw.githubusercontent.com/646timur-cell/pulhra_main/6d263882b4f959bbf2fd9c4e638766b4d9f9ea94/build/pulhra-1.5.1.fwsc", false,
         "https://raw.githubusercontent.com/646timur-cell/pulhra_main/HEAD/build/pulhra-%s.fwsc", Route::VERSION},
        // LUXR 2026.12.12
        {"orbitator/LUXR", 610063u,
         "0114098fb4b42627560e308d684e6790a4d1a9c7c92a3751a13b81727da98b6d",
         "https://orbitator.github.io/LUXR/luxr.fwsc", false,
         nullptr, Route::FIXED},
    };
    *count = sizeof entries / sizeof entries[0];
    return entries;
}

static constexpr size_t URL_CAPACITY = 256;

inline bool safe_component(const char *value) {
    return hub_release::valid_tag(value) && !strstr(value, "..");
}

inline bool safe_asset_filename(const char *filename) {
    if (!filename || !*filename || strstr(filename, "..")) return false;
    for (const char *p = filename; *p; ++p)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' ||
              *p == '.' || *p == '+')) return false;
    return true;
}

// Release tags for the audited release layouts. For the three delirioux
// projects, the catalogue version can carry a build commit suffix, whereas
// the actual GitHub tag contains only the version before the suffix.
inline bool release_component(const Route &route, const hub_catalog::HubEntry &entry,
                              char (&component)[24]) {
    if (!memchr(entry.version, 0, sizeof entry.version) || !safe_component(entry.version)) return false;
    snprintf(component, sizeof component, "%s", entry.version);
    if (route.mode == Route::RAINBOW) {
        const char *suffix = strstr(entry.version, "-rb");
        if (!suffix || !suffix[3]) return false;
        for (const char *p = suffix + 3; *p; ++p) if (*p < '0' || *p > '9') return false;
        snprintf(component, sizeof component, "%s", suffix + 3);
    } else if (route.mode == Route::RELEASE_FILENAME) {
        char *suffix = strrchr(component, '-');
        if (suffix) {
            if (strlen(suffix + 1) != 7) return false;
            for (const char *p = suffix + 1; *p; ++p)
                if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f') ||
                      (*p >= 'A' && *p <= 'F'))) return false;
            *suffix = 0;
        }
    }
    return safe_component(component);
}

inline bool url_for(const Route &route, const hub_catalog::HubEntry &entry,
                    char *out, size_t capacity) {
    if (!out || !capacity) return false;
    out[0] = 0;
    char filename[88];
    if (!entry.size || !hub_catalog::valid_sha256(entry.sha256) ||
        !hub_security::safe_firmware_filename(entry.pkg, filename, sizeof filename)) return false;
    int n = 0;
    if (route.mode == Route::FIXED ||
        (entry.size == route.size && strcasecmp(entry.sha256, route.sha256) == 0)) {
        n = snprintf(out, capacity, "%s", route.url);
    } else {
        char component[24];
        if (!release_component(route, entry, component)) return false;
        switch (route.mode) {
        case Route::VERSION:
            n = snprintf(out, capacity, route.pattern, component);
            break;
        case Route::VERSION_TWICE:
        case Route::RAINBOW:
            n = snprintf(out, capacity, route.pattern, component, component);
            break;
        case Route::RELEASE_FILENAME:
            // The Hub filename is a candidate, not proof of the creator name.
            // A release-tag lookup can resolve a renamed asset if this misses.
            if (!safe_asset_filename(filename)) return false;
            n = snprintf(out, capacity, route.pattern, component, filename);
            break;
        case Route::FIXED: return false;
        }
    }
    if (n <= 0 || static_cast<size_t>(n) >= capacity) { out[0] = 0; return false; }
    return true;
}

inline const Route *find(const hub_catalog::HubEntry &entry, const char *repository) {
    if (!hub_security::valid_github_repository(repository)) return nullptr;
    size_t count;
    const Route *table = routes(&count);
    for (size_t i = 0; i < count; ++i) {
        if (strcasecmp(repository, table[i].repository) != 0) continue;
        char url[URL_CAPACITY];
        return url_for(table[i], entry, url, sizeof url) ? &table[i] : nullptr;
    }
    return nullptr;
}

inline bool inferred_tag(const Route &route, const hub_catalog::HubEntry &entry,
                         char *out, size_t capacity) {
    if (!out || !capacity) return false;
    out[0] = 0;
    char component[24];
    if (!route.release || !release_component(route, entry, component)) return false;
    const int n = snprintf(out, capacity, "%s%s", route.mode == Route::RAINBOW ? "rainbow-" : "v", component);
    return n > 0 && static_cast<size_t>(n) < capacity;
}

// Only a constructed release URL may redirect, and only to the authenticated
// release-asset host. Raw and Pages URLs never redirect. The initial URL is
// generated exclusively by url_for, not from remote URL fields.
inline bool redirect(const Route &route, const char *initial, const char *current,
                     const char *location, char *out, size_t capacity) {
    if (!route.release || !initial || !current || !location || !out || !capacity) return false;
    char release_prefix[160];
    const int n = snprintf(release_prefix, sizeof release_prefix,
                           "https://github.com/%s/releases/download/", route.repository);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof release_prefix ||
        strncmp(initial, release_prefix, static_cast<size_t>(n)) != 0) return false;
    static constexpr char prefix[] = "https://release-assets.githubusercontent.com/";
    if (strcmp(current, initial) != 0 && strncmp(current, prefix, sizeof prefix - 1) != 0)
        return false;
    return hub_security::github_redirect_url(current, location, out, capacity) &&
           strncmp(out, prefix, sizeof prefix - 1) == 0;
}

// Absence is not a transport, authentication or resource failure.
inline bool unavailable(int http_code) { return http_code == 404 || http_code == 410; }

enum Attempt : uint8_t { ATTEMPT_SUCCESS, ATTEMPT_NEXT, ATTEMPT_STOP };

// The same bounded ordering is exercised by host tests and by the device.
// ATTEMPT_NEXT means a missing/non-matching file, not a transport or storage error.
// Never fetch the same numeric asset twice or resolve the same tag twice.
template <typename FetchAsset, typename ResolveTag, typename FetchCreator>
Attempt acquire(uint64_t asset, const char *tag, bool creator, const char *inferred,
                FetchAsset fetch_asset, ResolveTag resolve_tag, FetchCreator fetch_creator) {
    uint64_t tried[3]{};
    size_t count = 0;
    auto try_asset = [&](uint64_t id) -> Attempt {
        if (!id) return ATTEMPT_STOP;
        for (size_t i = 0; i < count; ++i) if (tried[i] == id) return ATTEMPT_NEXT;
        if (count >= sizeof tried / sizeof tried[0]) return ATTEMPT_STOP;
        tried[count++] = id;
        return fetch_asset(id);
    };
    auto try_tag = [&](const char *value) -> Attempt {
        uint64_t id = 0;
        const Attempt result = resolve_tag(value, &id);
        return result == ATTEMPT_SUCCESS ? try_asset(id) : result;
    };
    Attempt result = ATTEMPT_NEXT;
    if (asset && (result = try_asset(asset)) != ATTEMPT_NEXT) return result;
    if (tag && *tag && (result = try_tag(tag)) != ATTEMPT_NEXT) return result;
    if (creator && (result = fetch_creator()) != ATTEMPT_NEXT) return result;
    if (creator && inferred && *inferred && (!tag || strcmp(tag, inferred) != 0))
        return try_tag(inferred);
    return ATTEMPT_NEXT;
}


}  // namespace hub_origin
