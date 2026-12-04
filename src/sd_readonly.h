// Cardputer/Arduino adapters for the bounded read-only SD foundation.
#pragma once

#include <SD.h>

#include "inspection_service.h"
#include "sd_readonly_core.h"

namespace sdreadonly {

class ArduinoReadOnlyFile {
public:
    bool valid() const { return static_cast<bool>(file_); }
    uint64_t size() const { return valid() ? static_cast<uint64_t>(file_.size()) : 0; }
    bool seek(uint32_t offset) { return valid() && file_.seek(offset); }
    size_t read(uint8_t *buffer, size_t length) { return valid() ? file_.read(buffer, length) : 0; }
    void close() {
        if (file_) file_.close();
        file_ = File{};
    }

private:
    friend class ArduinoReadOnlyFilesystem;
    File file_;
};

class ArduinoReadOnlyFilesystem {
public:
    using File = ArduinoReadOnlyFile;

    bool open_read(const char *path, File *out);
    DirectoryStatus scan_directory(const char *path, DirectoryVisitor visitor, void *context);
};

ArduinoReadOnlyFilesystem &read_only_filesystem();

class SdFileStream final : public BasicSdFileStream<ArduinoReadOnlyFilesystem> {
public:
    SdFileStream() : BasicSdFileStream<ArduinoReadOnlyFilesystem>(read_only_filesystem()) {}
};

// Catalog entry point used by Inspector. It performs no mounting or writes.
void scan_firmware_catalog(FirmwareCatalog *catalog, const CatalogOptions &options = CatalogOptions{});

// Opens one selected path through FILE_READ, rejects a stale catalog size before
// parsing, runs the portable service, and closes the file on every return path.
bool inspect_file(const char *path, uint32_t expected_size,
                  inspection::Result *result, inspection::Workspace *workspace,
                  const inspection::Options &options = inspection::Options{});

}  // namespace sdreadonly