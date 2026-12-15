#include "hub_release.h"
#include "hub_security.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

namespace hub_release {

bool valid_tag(const char *tag) {
    // One bounded, unambiguous URL path component. All six current tag-only
    // releases use this alphabet; other tag forms remain manual installs.
    if (!tag || !*tag || strlen(tag) > 96 || !strcmp(tag, ".") || !strcmp(tag, "..")) return false;
    for (const char *p = tag; *p; ++p)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' || *p == '.')) return false;
    return true;
}

bool api_url(const char *repository, const char *tag, char *url, size_t capacity) {
    if (!url || !capacity) return false;
    url[0] = 0;
    if (!hub_security::valid_github_repository(repository) || !valid_tag(tag)) return false;
    const char *slash = strchr(repository, '/');
    const size_t owner = static_cast<size_t>(slash - repository);
    if ((owner == 1 && repository[0] == '.') ||
        (owner == 2 && !memcmp(repository, "..", 2)) ||
        !strcmp(slash + 1, ".") || !strcmp(slash + 1, "..")) return false;
    const int n = snprintf(url, capacity, "%s/repos/%s/releases/tags/%s",
                           hub_security::GITHUB_API_ORIGIN, repository, tag);
    return n > 0 && static_cast<size_t>(n) < capacity;
}

namespace {

// Bounded streaming JSON reader. Unknown fields are consumed, not retained;
// only top-level tag_name/assets and direct asset fields influence selection.
class Json {
public:
    Json(ReadByte read, void *context) : read_(read), context_(context) { advance(); }
    int peek() { space(); return ch_; }
    bool take(int c) { space(); if (ch_ != c) return false; advance(); return true; }
    bool complete() { space(); return ch_ == -1; }
    bool literal(const char *s) {
        space();
        while (*s) { if (ch_ != *s++) return false; advance(); }
        return true;
    }
    bool string(char *out, size_t capacity) {
        if (!take('"')) return false;
        size_t used = 0;
        bool representable = true;
        while (ch_ != '"') {
            if (ch_ < 32) return false;
            int c = ch_;
            advance();
            if (c == '\\') {
                c = ch_;
                advance();
                switch (c) {
                    case '"': case '\\': case '/': break;
                    case 'b': c = '\b'; break;
                    case 'f': c = '\f'; break;
                    case 'n': c = '\n'; break;
                    case 'r': c = '\r'; break;
                    case 't': c = '\t'; break;
                    case 'u': {
                        c = 0;
                        for (int i = 0; i < 4; ++i) {
                            int h = ch_;
                            if (h >= '0' && h <= '9') h -= '0';
                            else if (h >= 'a' && h <= 'f') h = h - 'a' + 10;
                            else if (h >= 'A' && h <= 'F') h = h - 'A' + 10;
                            else return false;
                            c = c * 16 + h;
                            advance();
                        }
                        if (!c || c > 127) representable = false;
                        break;
                    }
                    default: return false;
                }
            }
            if (out && used + 1 < capacity) out[used++] = static_cast<char>(c);
            else if (out) representable = false;
        }
        advance();
        if (out && capacity) out[representable ? used : 0] = 0;
        return true;
    }
    bool number(uint64_t *integer = nullptr) {
        space();
        bool integral = true, overflow = false;
        if (ch_ == '-') { integral = false; advance(); }
        if (!digit()) return false;
        uint64_t value = 0;
        if (ch_ == '0') advance();
        else while (digit()) {
            const uint64_t d = static_cast<uint64_t>(ch_ - '0');
            if (value > (UINT64_MAX - d) / 10) overflow = true;
            else value = value * 10 + d;
            advance();
        }
        if (ch_ == '.') {
            integral = false; advance();
            if (!digit()) return false;
            while (digit()) advance();
        }
        if (ch_ == 'e' || ch_ == 'E') {
            integral = false; advance();
            if (ch_ == '+' || ch_ == '-') advance();
            if (!digit()) return false;
            while (digit()) advance();
        }
        if (integer) {
            if (!integral || overflow) return false;
            *integer = value;
        }
        return true;
    }
    bool skip(unsigned depth = 0) {
        if (depth > 16) return false;
        const int c = peek();
        if (c == '"') return string(nullptr, 0);
        if (c == 't') return literal("true");
        if (c == 'f') return literal("false");
        if (c == 'n') return literal("null");
        if (c != '[' && c != '{') return number();
        const int end = c == '[' ? ']' : '}';
        advance();
        if (take(end)) return true;
        do {
            if (c == '{' && (!string(nullptr, 0) || !take(':'))) return false;
            if (!skip(depth + 1)) return false;
        } while (take(','));
        return take(end);
    }
private:
    void advance() {
        if (ch_ < 0) return;
        ch_ = read_(context_);
        if (ch_ >= 0 && (++count_ > RESPONSE_LIMIT || ch_ > 255)) ch_ = -2;
    }
    void space() { while (ch_ == ' ' || ch_ == '\r' || ch_ == '\n' || ch_ == '\t') advance(); }
    bool digit() const { return ch_ >= '0' && ch_ <= '9'; }
    ReadByte read_;
    void *context_;
    int ch_ = 0;
    size_t count_ = 0;
};

struct Matches {
    uint64_t exact = 0, unknown = 0;
    unsigned exact_count = 0, unknown_count = 0;
};

bool asset(Json &j, uint32_t size, const char *sha, Matches &matches) {
    if (!j.take('{')) return false;
    uint64_t id = 0, bytes = 0;
    char name[256]{}, digest[80]{}, state[16]{};
    unsigned seen = 0;
    bool no_digest = true;
    if (j.take('}')) return true;
    do {
        char key[32];
        if (!j.string(key, sizeof key) || !j.take(':')) return false;
        unsigned bit = 0;
        bool ok;
        if (!strcmp(key, "id")) { bit = 1; ok = j.number(&id); }
        else if (!strcmp(key, "size")) { bit = 2; ok = j.number(&bytes); }
        else if (!strcmp(key, "name")) { bit = 4; ok = j.string(name, sizeof name); }
        else if (!strcmp(key, "state")) { bit = 8; ok = j.string(state, sizeof state); }
        else if (!strcmp(key, "digest")) {
            bit = 16;
            if (j.peek() == 'n') ok = j.literal("null");
            else { no_digest = false; ok = j.string(digest, sizeof digest); }
        } else ok = j.skip();
        if (!ok || (seen & bit)) return false;
        seen |= bit;
    } while (j.take(','));
    if (!j.take('}')) return false;
    const size_t length = strlen(name);
    if ((seen & 15) != 15 || !id || bytes != size || strcmp(state, "uploaded") ||
        length < 5 || strcasecmp(name + length - 5, ".fwsc")) return true;
    // The original filename is never used as a local path or network URL.
    if (no_digest) { ++matches.unknown_count; matches.unknown = id; }
    else if (!strncmp(digest, "sha256:", 7) && !strcasecmp(digest + 7, sha)) {
        ++matches.exact_count; matches.exact = id;
    }
    return true;
}

}  // namespace

Result resolve(ReadByte read, void *context, const char *tag, uint32_t size,
               const char *sha256, uint64_t *asset_id) {
    if (!asset_id) return INVALID_RESPONSE;
    *asset_id = 0;
    if (!read || !valid_tag(tag) || !size || !sha256 || strlen(sha256) != 64 ||
        strspn(sha256, "0123456789abcdefABCDEF") != 64) return INVALID_RESPONSE;
    Json j(read, context);
    if (!j.take('{')) return INVALID_RESPONSE;
    bool seen_tag = false, seen_assets = false;
    Matches matches;
    do {
        char key[32];
        if (!j.string(key, sizeof key) || !j.take(':')) return INVALID_RESPONSE;
        if (!strcmp(key, "tag_name")) {
            char actual[97];
            if (seen_tag || !j.string(actual, sizeof actual) || strcmp(tag, actual)) return INVALID_RESPONSE;
            seen_tag = true;
        } else if (!strcmp(key, "assets")) {
            if (seen_assets || !j.take('[')) return INVALID_RESPONSE;
            seen_assets = true;
            if (!j.take(']')) {
                do { if (!asset(j, size, sha256, matches)) return INVALID_RESPONSE; } while (j.take(','));
                if (!j.take(']')) return INVALID_RESPONSE;
            }
        } else if (!j.skip()) return INVALID_RESPONSE;
    } while (j.take(','));
    if (!j.take('}') || !j.complete() || !seen_tag || !seen_assets) return INVALID_RESPONSE;
    if (matches.exact_count == 1) *asset_id = matches.exact;
    else if (matches.exact_count > 1 || matches.unknown_count > 1) return AMBIGUOUS;
    else if (matches.unknown_count == 1) *asset_id = matches.unknown;
    return *asset_id ? FOUND : NO_MATCH;
}

}  // namespace hub_release
