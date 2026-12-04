#pragma once

#include <stdint.h>

#include <string>
#include <vector>

#include "fm1pkg.h"

namespace fm1pkg {

struct DownloadLimits {
    uint64_t maximum_bytes = 16 * 1024 * 1024;
    uint32_t connect_timeout_seconds = 15;
    uint32_t total_timeout_seconds = 120;
    uint32_t maximum_redirects = 5;
};

class Downloader {
public:
    virtual ~Downloader() = default;
    virtual bool download(const std::string &url, const std::string &destination,
                          const DownloadLimits &limits, std::string *error) = 0;
};

class CurlDownloader : public Downloader {
public:
    bool download(const std::string &url, const std::string &destination,
                  const DownloadLimits &limits, std::string *error) override;
};

struct ImportResult {
    RecognitionReport recognition;
    std::string downloaded_path;
    std::string package_path;
    bool package_created = false;
};

bool validate_https_url(const std::string &url, std::string *error);
bool redirect_scheme_allowed(const std::string &scheme);
std::vector<std::string> curl_arguments(const std::string &url,
                                        const std::string &destination,
                                        const DownloadLimits &limits);
bool import_downloaded_file(const std::string &source_path,
                            const std::string &requested_output_path,
                            ImportResult *result, std::string *error);
bool import_url(const std::string &url, const std::string &working_directory,
                const std::string &requested_output_path, Downloader &downloader,
                const DownloadLimits &limits, ImportResult *result, std::string *error);

}  // namespace fm1pkg