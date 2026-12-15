#include "hub_release.h"
#include <stdio.h>
#include <string.h>
#include <string>

namespace {
const char *HASH = "286ef5db0b3c683b6a4994cce921d467a338b904b82fe34a94a200eadf48fc16";
struct Input {
    std::string body;
    size_t pos = 0;
    bool failure = false;
    static int read(void *context) {
        auto &in = *static_cast<Input *>(context);
        if (in.pos == in.body.size()) return in.failure ? -2 : -1;
        return static_cast<unsigned char>(in.body[in.pos++]);
    }
};
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); return false; } } while (0)
std::string asset(const char *id = "9876543210", const char *size = "610154",
                  const char *digest = "null", const char *name = "felucca-4.0.2.fwsc",
                  const char *state = "uploaded") {
    return std::string("{\"id\":") + id + ",\"name\":\"" + name +
        "\",\"size\":" + size + ",\"digest\":" + digest + ",\"state\":\"" + state +
        "\",\"uploader\":{\"id\":42,\"size\":12,\"nested\":[true,false,null,1.25e-3]}}";
}
std::string release(const std::string &assets, const char *tag = "v4.0.2") {
    return std::string("{\"body\":\"text with \\\"assets\\\" and \\u2603\",\"id\":123,\"author\":{\"id\":777},\"assets\":[") + assets +
        "],\"tag_name\":\"" + tag + "\"}";
}
bool expect(const std::string &json, hub_release::Result wanted, uint64_t id = 0, bool failure = false) {
    Input input{json, 0, failure};
    uint64_t actual = 999;
    CHECK(hub_release::resolve(Input::read, &input, "v4.0.2", 610154, HASH, &actual) == wanted);
    CHECK(actual == id);
    return true;
}
bool urls() {
    char url[256];
    CHECK(hub_release::api_url("zvenson/dxsloop", "v4.0.2", url, sizeof url));
    CHECK(!strcmp(url, "https://api.github.com/repos/zvenson/dxsloop/releases/tags/v4.0.2"));
    for (const char *tag : {"", "..", ".", "v1/2", "v1?x", "v1#x", "v1%2f", "a b", "a\\b"})
        CHECK(!hub_release::api_url("zvenson/dxsloop", tag, url, sizeof url));
    for (const char *repo : {"../repo", "owner/..", "https://evil/repo", "owner/repo/extra", "owner/repo?x"})
        CHECK(!hub_release::api_url(repo, "v1", url, sizeof url));
    CHECK(!hub_release::api_url("zvenson/dxsloop", "v4.0.2", url, 8));
    return true;
}
bool candidate_selection() {
    const std::string hash = std::string("\"sha256:") + HASH + "\"";
    CHECK(expect(release(asset()), hub_release::FOUND, 9876543210ULL));
    CHECK(expect(release(asset("1", "1") + "," + asset()), hub_release::FOUND, 9876543210ULL));
    CHECK(expect(release(asset("1", "610154", hash.c_str()) + "," + asset()), hub_release::FOUND, 1));
    CHECK(expect(release(asset() + "," + asset("2")), hub_release::AMBIGUOUS));
    CHECK(expect(release(asset("1", "610154", hash.c_str()) + "," + asset("2", "610154", hash.c_str())), hub_release::AMBIGUOUS));
    CHECK(expect(release(asset("1", "610154", "\"sha256:wrong\"")), hub_release::NO_MATCH));
    CHECK(expect(release(asset("1", "610154", "null", "source.zip")), hub_release::NO_MATCH));
    CHECK(expect(release(asset("1", "610154", "null", "x.fwsc", "new")), hub_release::NO_MATCH));
    CHECK(expect(release(asset("0")), hub_release::NO_MATCH));
    CHECK(expect(release(""), hub_release::NO_MATCH));
    return true;
}
bool malformed() {
    const auto valid = release(asset());
    CHECK(expect(release(asset(), "v4.0.1"), hub_release::INVALID_RESPONSE));
    CHECK(expect(release(asset("18446744073709551616")), hub_release::INVALID_RESPONSE));
    CHECK(expect(release(asset("1.5")), hub_release::INVALID_RESPONSE));
    CHECK(expect(release(asset("1,\"id\":2")), hub_release::INVALID_RESPONSE));
    CHECK(expect(valid.substr(0,valid.size()-1), hub_release::INVALID_RESPONSE));
    CHECK(expect(valid + "x", hub_release::INVALID_RESPONSE));
    CHECK(expect(valid, hub_release::INVALID_RESPONSE, 0, true));
    CHECK(expect(valid + std::string(hub_release::RESPONSE_LIMIT, ' '), hub_release::INVALID_RESPONSE));
    CHECK(expect("{\"tag_name\":\"v4.0.2\",\"assets\":[],\"assets\":[]}", hub_release::INVALID_RESPONSE));
    CHECK(expect("{\"tag_name\":\"v4.0.2\",\"other\":{\"assets\":[" + asset() + "]}}", hub_release::INVALID_RESPONSE));
    CHECK(expect("{\"tag_name\":\"v4.0.2\",\"assets\":[],\"other\":" + std::string(20,'[') + "0" + std::string(20,']') + "}", hub_release::INVALID_RESPONSE));
    return true;
}
}
int main() {
    if (!urls() || !candidate_selection() || !malformed()) return 1;
    puts("PASS safe release URLs\nPASS unique asset selection and digest preference\nPASS malformed, ambiguous, incomplete and bounded response handling\n3 passed, 0 failed");
}
