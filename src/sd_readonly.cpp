#include "sd_readonly.h"

#include <stdio.h>

namespace sdreadonly {

bool ArduinoReadOnlyFilesystem::open_read(const char *path, File *out) {
    if (!out) return false;
    out->close();
    out->file_ = SD.open(path, FILE_READ);
    if (!out->valid() || out->file_.isDirectory()) {
        out->close();
        return false;
    }
    return true;
}

ArduinoReadOnlyFilesystem &read_only_filesystem() {
    static ArduinoReadOnlyFilesystem filesystem;
    return filesystem;
}

DirectoryStatus ArduinoReadOnlyFilesystem::scan_directory(const char *path, DirectoryVisitor visitor, void *context) {
    if (!path || !visitor) return DirectoryStatus::INACCESSIBLE;
    if (!SD.exists(path)) return DirectoryStatus::NOT_FOUND;
    ::File directory = SD.open(path, FILE_READ);
    if (!directory || !directory.isDirectory()) {
        if (directory) directory.close();
        return DirectoryStatus::INACCESSIBLE;
    }
    for (;;) {
        ::File child = directory.openNextFile(FILE_READ);
        if (!child) break;
        DirectoryEntry entry;
        entry.name = child.name();
        entry.size = static_cast<uint64_t>(child.size());
        entry.is_directory = child.isDirectory();
        entry.accessible = true;
        const bool keep_scanning = visitor(context, entry);
        child.close();
        if (!keep_scanning) break;
    }
    directory.close();
    return DirectoryStatus::OK;
}

void scan_firmware_catalog(FirmwareCatalog *catalog, const CatalogOptions &options) {
    if (!catalog) return;
    catalog->scan(read_only_filesystem(), options);
}

namespace {

bool probe_stream_size(void *context, uint32_t *size) {
    return context && static_cast<SdFileStream *>(context)->current_size(size);
}

inspection::ErrorCategory probe_stream_error(void *context) {
    if (!context) return inspection::ERROR_READ_FAILED;
    switch (static_cast<SdFileStream *>(context)->status()) {
        case StreamStatus::SEEK_FAILED: return inspection::ERROR_SEEK_FAILED;
        case StreamStatus::SHORT_READ: return inspection::ERROR_SHORT_READ;
        case StreamStatus::CANCELLED: return inspection::ERROR_CANCELLED;
        default: return inspection::ERROR_READ_FAILED;
    }
}

void close_stream(void *context) {
    if (context) static_cast<SdFileStream *>(context)->close();
}

void publish_open_failure(StreamStatus status, inspection::Result *result) {
    if (!result) return;
    *result = inspection::Result{};
    result->status = inspection::STATUS_FAILED;
    result->outcome = inspection::OUTCOME_UNKNOWN;
    result->error = status == StreamStatus::FILE_TOO_LARGE
                        ? inspection::ERROR_FILE_TOO_LARGE
                        : inspection::ERROR_OPEN_FAILED;
    if (result->error == inspection::ERROR_OPEN_FAILED) {
        result->diagnostic.category = inspection::DIAGNOSTIC_IO_FAILURE;
        snprintf(result->diagnostic.detail, sizeof(result->diagnostic.detail), "%s",
                 inspection::error_name(result->error));
    }
    snprintf(result->detail, sizeof(result->detail), "%s",
             inspection::error_name(result->error));
}

}  // namespace

bool inspect_file(const char *path, uint32_t expected_size,
                  inspection::Result *result, inspection::Workspace *workspace,
                  const inspection::Options &options) {
    SdFileStream stream;
    if (!stream.open(path)) {
        publish_open_failure(stream.status(), result);
        return true;
    }
    if (stream.size != expected_size) {
        if (result) {
            *result = inspection::Result{};
            result->file_size = stream.size;
            result->status = inspection::STATUS_FAILED;
            result->outcome = inspection::OUTCOME_UNKNOWN;
            result->error = inspection::ERROR_FILE_SIZE_CHANGED;
            result->diagnostic.category = inspection::DIAGNOSTIC_IO_FAILURE;
            snprintf(result->diagnostic.detail, sizeof(result->diagnostic.detail), "%s",
                     inspection::error_name(result->error));
            snprintf(result->detail, sizeof(result->detail), "%s",
                     inspection::error_name(result->error));
        }
        stream.close();
        return true;
    }
    inspection::Options monitored = options;
    monitored.size_probe = probe_stream_size;
    monitored.size_probe_context = &stream;
    monitored.error_probe = probe_stream_error;
    monitored.error_probe_context = &stream;
    monitored.close = close_stream;
    monitored.close_context = &stream;
    const bool ok = inspection::inspect(stream, result, workspace, monitored);
    return ok;
}

}  // namespace sdreadonly