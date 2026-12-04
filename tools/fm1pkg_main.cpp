#include "fm1pkg.h"
#include "fm1pkg_import.h"

#include <stdlib.h>
#include <stdio.h>

#include <iostream>

namespace {

void usage(const char *program) {
    fprintf(stderr,
            "Usage:\n"
            "  %s import [HTTPS-URL [OUTPUT.fm1pkg]]\n"
            "  %s recognise ORIGINAL.fwsc\n"
            "  %s build-sloop-2.8.5 ORIGINAL.fwsc OUTPUT.fm1pkg\n"
            "  %s build-transit-0.1.4 ORIGINAL.fwsc OUTPUT.fm1pkg\n"
            "  %s build-felucca-1.8.2 ORIGINAL.fwsc OUTPUT.fm1pkg\n"
            "  %s inspect PACKAGE.fm1pkg\n"
            "  %s simulate PACKAGE.fm1pkg INITIAL-1M.bin OUTPUT-1M.bin\n",
            program, program, program, program, program, program, program);
}

bool load_package(const char *path, fm1pkg::Package *package, std::string *error) {
    std::vector<uint8_t> bytes;
    return fm1pkg::read_file(path, &bytes, error) && fm1pkg::decode_package(bytes, package, error);
}

void print_recognition(const fm1pkg::RecognitionReport &report) {
    printf("recognition: %s\n", fm1pkg::recognition_level_name(report.level));
    printf("inspection: %s\n", fm1pkg::inspection_status_name(report.inspection));
    printf("size: %u bytes\n", report.source_size);
    printf("sha256: %s\n", fm1pkg::digest_hex(report.sha256).c_str());
    if (!report.family_id.empty()) printf("family: %s\n", report.family_id.c_str());
    if (!report.release_id.empty()) printf("release: %s\n", report.release_id.c_str());
    if (!report.profile_id.empty()) printf("profile: %s\n", report.profile_id.c_str());
    if (report.inspection == fm1pkg::INSPECTION_VALID_FWSC) {
        printf("FWSC identity: %s\n", report.contents.identity);
        printf("logical size: %u\n", report.contents.logical_size);
        printf("components: %u\n", report.contents.component_count);
        for (uint16_t i = 0; i < report.contents.component_count; i++) {
            const fw::ComponentInfo &component = report.contents.components[i];
            printf("  %u: %s type=%u index=%u logical_offset=0x%X size=%u crc16=%04X verified\n",
                   i, component.name[0] ? component.name : "unnamed", component.type,
                   component.index, component.logical_offset, component.size,
                   component.declared_crc);
        }
    } else if (!report.inspection_error.empty()) {
        printf("inspection error: %s\n", report.inspection_error.c_str());
    }
    if (!report.evidence.empty()) {
        printf("evidence:\n");
        for (const std::string &item : report.evidence) printf("  + %s\n", item.c_str());
    }
    if (!report.discrepancies.empty()) {
        printf("discrepancies/limits:\n");
        for (const std::string &item : report.discrepancies) printf("  - %s\n", item.c_str());
    }
    if (report.level != fm1pkg::RECOGNITION_EXACT_MATCH) {
        printf("automatic packaging: denied; exact registered release required\n");
    }
}

}  // namespace

int main(int argc, char **argv) {
    if (argc < 2) { usage(argv[0]); return 2; }
    std::string error;
    std::string command = argv[1];
    if (command == "import" && argc >= 2 && argc <= 4) {
        std::string url;
        if (argc >= 3) {
            url = argv[2];
        } else {
            printf("Full HTTPS firmware URL: ");
            fflush(stdout);
            if (!std::getline(std::cin, url) || url.empty()) {
                fprintf(stderr, "fm1pkg: no URL supplied\n");
                return 1;
            }
        }
        std::string output = argc == 4 ? argv[3] : "";
        fm1pkg::CurlDownloader downloader;
        fm1pkg::DownloadLimits limits;
        fm1pkg::ImportResult result;
        printf("Downloading into .fm1pkg-imports (HTTPS only, maximum %llu bytes)...\n",
               (unsigned long long)limits.maximum_bytes);
        if (!fm1pkg::import_url(url, ".fm1pkg-imports", output, downloader, limits,
                                &result, &error)) {
            fprintf(stderr, "fm1pkg: %s\n", error.c_str());
            return 1;
        }
        printf("downloaded: %s\n", result.downloaded_path.c_str());
        print_recognition(result.recognition);
        if (result.package_created) {
            printf("verified deterministic package: %s\n", result.package_path.c_str());
            printf("NOT AUTHORISED FOR LIVE FLASHING\n");
        }
        return 0;
    }
    if (command == "recognise" && argc == 3) {
        std::vector<uint8_t> source_bytes;
        if (!fm1pkg::read_file(argv[2], &source_bytes, &error)) {
            fprintf(stderr, "fm1pkg: %s\n", error.c_str()); return 1;
        }
        fm1pkg::MemoryStream source(source_bytes);
        fm1pkg::RecognitionReport report;
        if (!fm1pkg::recognise_firmware(source, &report, &error)) {
            fprintf(stderr, "fm1pkg: %s\n", error.c_str()); return 1;
        }
        print_recognition(report);
        return 0;
    }
    if (command == "build-sloop-2.8.5" && argc == 4) {
        std::vector<uint8_t> source_bytes, package_bytes;
        if (!fm1pkg::read_file(argv[2], &source_bytes, &error)) {
            fprintf(stderr, "fm1pkg: %s\n", error.c_str()); return 1;
        }
        fm1pkg::MemoryStream source(source_bytes);
        if (!fm1pkg::build_sloop_285_package(source, &package_bytes, &error) ||
            !fm1pkg::write_file(argv[3], package_bytes, &error)) {
            fprintf(stderr, "fm1pkg: %s\n", error.c_str()); return 1;
        }
        printf("created %s (%zu bytes)\n", argv[3], package_bytes.size());
        printf("NOT AUTHORISED FOR LIVE FLASHING\n");
        return 0;
    }
    if (command == "build-transit-0.1.4" && argc == 4) {
        std::vector<uint8_t> source_bytes, package_bytes;
        if (!fm1pkg::read_file(argv[2], &source_bytes, &error)) {
            fprintf(stderr, "fm1pkg: %s\n", error.c_str()); return 1;
        }
        const fm1pkg::PackagingProfile *profile =
            fm1pkg::find_packaging_profile("transitfm1.0.1.4");
        if (!profile || !profile->builder) {
            fprintf(stderr, "fm1pkg: TransitFM1 0.1.4 profile is not registered\n"); return 1;
        }
        fm1pkg::MemoryStream source(source_bytes);
        if (!profile->builder(source, *profile, &package_bytes, &error) ||
            !fm1pkg::write_file(argv[3], package_bytes, &error)) {
            fprintf(stderr, "fm1pkg: %s\n", error.c_str()); return 1;
        }
        printf("created %s (%zu bytes)\n", argv[3], package_bytes.size());
        printf("NOT AUTHORISED FOR LIVE FLASHING\n");
        return 0;
    }
    if (command == "build-felucca-1.8.2" && argc == 4) {
        std::vector<uint8_t> source_bytes, package_bytes;
        if (!fm1pkg::read_file(argv[2], &source_bytes, &error)) {
            fprintf(stderr, "fm1pkg: %s\n", error.c_str()); return 1;
        }
        const fm1pkg::PackagingProfile *profile =
            fm1pkg::find_packaging_profile("felucca.1.8.2");
        if (!profile || !profile->builder) {
            fprintf(stderr, "fm1pkg: Felucca 1.8.2 profile is not registered\n"); return 1;
        }
        fm1pkg::MemoryStream source(source_bytes);
        if (!profile->builder(source, *profile, &package_bytes, &error) ||
            !fm1pkg::write_file(argv[3], package_bytes, &error)) {
            fprintf(stderr, "fm1pkg: %s\n", error.c_str()); return 1;
        }
        printf("created %s (%zu bytes)\n", argv[3], package_bytes.size());
        printf("NOT AUTHORISED FOR LIVE FLASHING\n");
        return 0;
    }
    if (command == "inspect" && argc == 3) {
        fm1pkg::Package package;
        if (!load_package(argv[2], &package, &error)) {
            fprintf(stderr, "fm1pkg: %s\n", error.c_str()); return 1;
        }
        printf("FM1PKG format %u\n", package.format_version);
        printf("internal integrity: verified\n\n[manifest]\n%s", package.manifest.canonical().c_str());
        printf("\n[payloads]\n");
        for (const auto &payload : package.payloads) {
            printf("%s  role=%s  size=%zu  sha256=%s  writable=%s\n", payload.id.c_str(),
                   payload.role.c_str(), payload.data.size(), fm1pkg::digest_hex(payload.sha256).c_str(),
                   payload.writable ? "candidate-only" : "no");
        }
        printf("\n[flash operations]\n");
        const std::string *count_text = package.manifest.find("operation.count");
        unsigned long count = count_text ? strtoul(count_text->c_str(), nullptr, 0) : 0;
        for (unsigned long i = 0; i < count; i++) {
            std::string prefix = "operation." + std::to_string(i) + ".";
            const std::string *id = package.manifest.find(prefix + "id");
            const std::string *type = package.manifest.find(prefix + "type");
            printf("%lu: %s (%s)\n", i, id ? id->c_str() : "missing-id", type ? type->c_str() : "missing-type");
        }
        std::string reason;
        fm1pkg::authorised_for_live_installation(package, &reason);
        printf("\n[live installation]\nDENIED: %s\n", reason.c_str());
        return 0;
    }
    if (command == "simulate" && argc == 5) {
        fm1pkg::Package package;
        std::vector<uint8_t> initial, result;
        if (!load_package(argv[2], &package, &error) ||
            !fm1pkg::read_file(argv[3], &initial, &error) ||
            !fm1pkg::simulate(package, initial, &result, &error) ||
            !fm1pkg::write_file(argv[4], result, &error)) {
            fprintf(stderr, "fm1pkg: %s\n", error.c_str()); return 1;
        }
        printf("simulated candidate operations into %s; no hardware transport was accessed\n", argv[4]);
        return 0;
    }
    usage(argv[0]);
    return 2;
}