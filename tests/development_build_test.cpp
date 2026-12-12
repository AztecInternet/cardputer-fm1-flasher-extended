#include "development_build.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace {

bool identifier_has_task_revision_format() {
    const char *identifier = development_build::IDENTIFIER;
    const char *separator = strchr(identifier, '-');
    if (!separator || separator == identifier || separator[1] != 'r' || !separator[2]) return false;
    for (const char *p = identifier; p < separator; ++p) {
        if (!isdigit(static_cast<unsigned char>(*p)) && *p != '.') return false;
    }
    for (const char *p = separator + 2; *p; ++p) {
        if (!isdigit(static_cast<unsigned char>(*p))) return false;
    }
    return true;
}

}  // namespace

int main() {
    if (strcmp(development_build::IDENTIFIER, "8.6.3-r10") != 0) {
        fprintf(stderr, "FAIL unexpected development identifier: %s\n",
                development_build::IDENTIFIER);
        return 1;
    }
    if (!identifier_has_task_revision_format()) {
        fprintf(stderr, "FAIL invalid TASK-rREVISION identifier: %s\n",
                development_build::IDENTIFIER);
        return 1;
    }
    printf("PASS development build identifier %s\n", development_build::IDENTIFIER);
    return 0;
}