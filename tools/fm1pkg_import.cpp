#include "fm1pkg_import.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <filesystem>

namespace fm1pkg {
namespace {

static std::string decimal(uint64_t value) {
    char text[32];
    snprintf(text, sizeof(text), "%llu", (unsigned long long)value);
    return text;
}

static bool regular_file_size(const std::string &path, uint64_t *size, std::string *error) {
    struct stat info {};
    if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < 0) {
        if (error) *error = "download did not produce a regular file";
        return false;
    }
    *size = (uint64_t)info.st_size;
    return true;
}

static bool write_file_exclusive(const std::string &path, const std::vector<uint8_t> &data,
                                 std::string *error) {
    int descriptor = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (descriptor < 0) {
        if (error) *error = errno == EEXIST ? "refusing to overwrite existing output: " + path
                                            : "cannot create output: " + path;
        return false;
    }
    size_t written = 0;
    while (written < data.size()) {
        ssize_t count = write(descriptor, data.data() + written, data.size() - written);
        if (count <= 0) {
            close(descriptor);
            unlink(path.c_str());
            if (error) *error = "failed writing output: " + path;
            return false;
        }
        written += (size_t)count;
    }
    if (close(descriptor) != 0) {
        unlink(path.c_str());
        if (error) *error = "failed closing output: " + path;
        return false;
    }
    return true;
}

static std::string next_download_path(const std::string &directory) {
    for (unsigned index = 1; index < 1000000; index++) {
        char name[40];
        snprintf(name, sizeof(name), "firmware-%06u.fwsc", index);
        std::filesystem::path candidate = std::filesystem::path(directory) / name;
        if (!std::filesystem::exists(candidate)) return candidate.string();
    }
    return {};
}

}  // namespace

bool validate_https_url(const std::string &url, std::string *error) {
    static const std::string prefix = "https://";
    if (url.compare(0, prefix.size(), prefix) != 0) {
        if (error) *error = "only full https:// firmware URLs are accepted";
        return false;
    }
    size_t authority_end = url.find_first_of("/?#", prefix.size());
    std::string authority = url.substr(prefix.size(), authority_end - prefix.size());
    if (authority.empty() || authority.find('@') != std::string::npos) {
        if (error) *error = "URL must contain a host and must not contain credentials";
        return false;
    }
    for (unsigned char character : url) {
        if (character <= 0x20 || character == 0x7f) {
            if (error) *error = "URL contains whitespace or control characters";
            return false;
        }
    }
    return true;
}

bool redirect_scheme_allowed(const std::string &scheme) {
    return scheme == "https";
}

std::vector<std::string> curl_arguments(const std::string &url,
                                        const std::string &destination,
                                        const DownloadLimits &limits) {
    (void)destination;
    return {
        "curl", "--fail", "--show-error", "--location", "--progress-bar",
        "--proto", "=https", "--proto-redir", "=https",
        "--connect-timeout", decimal(limits.connect_timeout_seconds),
        "--max-time", decimal(limits.total_timeout_seconds),
        "--max-redirs", decimal(limits.maximum_redirects),
        "--max-filesize", decimal(limits.maximum_bytes),
        "--user-agent", "FM1PKG-Offline-Importer/1", "--", url,
    };
}

bool CurlDownloader::download(const std::string &url, const std::string &destination,
                              const DownloadLimits &limits, std::string *error) {
    if (!validate_https_url(url, error)) return false;
    int output = open(destination.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (output < 0) {
        if (error) *error = errno == EEXIST ? "refusing to overwrite existing download: " + destination
                                            : "cannot create download: " + destination;
        return false;
    }
    std::vector<std::string> arguments = curl_arguments(url, destination, limits);
    std::vector<char *> argv;
    for (std::string &argument : arguments) argv.push_back(argument.data());
    argv.push_back(nullptr);

    pid_t child = fork();
    if (child == 0) {
        if (dup2(output, STDOUT_FILENO) < 0) _exit(126);
        close(output);
        execvp(argv[0], argv.data());
        _exit(127);
    }
    close(output);
    if (child < 0) {
        unlink(destination.c_str());
        if (error) *error = "failed to start curl";
        return false;
    }
    int status = 0;
    while (waitpid(child, &status, 0) < 0) {
        if (errno == EINTR) continue;
        unlink(destination.c_str());
        if (error) *error = "failed while waiting for curl";
        return false;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        unlink(destination.c_str());
        if (error) *error = WIFEXITED(status) && WEXITSTATUS(status) == 127
                                ? "curl is not installed or could not be executed"
                                : "HTTPS download failed; curl exit status " +
                                      decimal(WIFEXITED(status) ? WEXITSTATUS(status) : 128);
        return false;
    }
    uint64_t size = 0;
    if (!regular_file_size(destination, &size, error) || size == 0 || size > limits.maximum_bytes) {
        unlink(destination.c_str());
        if (size == 0 && error) *error = "downloaded file is empty";
        else if (size > limits.maximum_bytes && error) *error = "download exceeded the configured size limit";
        return false;
    }
    return true;
}

bool import_downloaded_file(const std::string &source_path,
                            const std::string &requested_output_path,
                            ImportResult *result, std::string *error) {
    if (!result) {
        if (error) *error = "no import result destination";
        return false;
    }
    *result = ImportResult{};
    result->downloaded_path = source_path;
    std::vector<uint8_t> source_bytes;
    if (!read_file(source_path.c_str(), &source_bytes, error)) return false;
    if (source_bytes.empty()) {
        if (error) *error = "downloaded firmware is empty";
        return false;
    }
    MemoryStream source(source_bytes);
    if (!recognise_firmware(source, &result->recognition, error)) return false;
    if (result->recognition.level != RECOGNITION_EXACT_MATCH) return true;

    const PackagingProfile *profile = find_packaging_profile(result->recognition.profile_id);
    if (!profile || !profile->builder) {
        if (error) *error = "exact recognition has no registered package builder";
        return false;
    }
    std::vector<uint8_t> package_bytes;
    if (!profile->builder(source, *profile, &package_bytes, error)) return false;
    Package verified;
    if (!decode_package(package_bytes, &verified, error)) return false;

    std::string output = requested_output_path;
    if (output.empty()) {
        std::filesystem::path path(source_path);
        path.replace_extension(".fm1pkg");
        output = path.string();
    }
    if (!write_file_exclusive(output, package_bytes, error)) return false;
    result->package_path = output;
    result->package_created = true;
    return true;
}

bool import_url(const std::string &url, const std::string &working_directory,
                const std::string &requested_output_path, Downloader &downloader,
                const DownloadLimits &limits, ImportResult *result, std::string *error) {
    if (!validate_https_url(url, error)) return false;
    std::error_code filesystem_error;
    std::filesystem::create_directories(working_directory, filesystem_error);
    if (filesystem_error || !std::filesystem::is_directory(working_directory)) {
        if (error) *error = "cannot create importer working directory: " + working_directory;
        return false;
    }
    std::string destination = next_download_path(working_directory);
    if (destination.empty()) {
        if (error) *error = "importer working directory has no available safe filename";
        return false;
    }
    if (!downloader.download(url, destination, limits, error)) return false;
    uint64_t downloaded_size = 0;
    if (!regular_file_size(destination, &downloaded_size, error) ||
        downloaded_size == 0 || downloaded_size > limits.maximum_bytes) {
        unlink(destination.c_str());
        if (downloaded_size == 0 && error) *error = "downloaded file is empty";
        else if (downloaded_size > limits.maximum_bytes && error) {
            *error = "download exceeded the configured size limit";
        }
        return false;
    }
    if (!import_downloaded_file(destination, requested_output_path, result, error)) return false;
    return true;
}

}  // namespace fm1pkg