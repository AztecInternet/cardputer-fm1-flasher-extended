"""Export the successful Cardputer ADV application image for distribution."""

from pathlib import Path
import hashlib
import os
import shutil
import tempfile

Import("env")

if env.IsIntegrationDump():
    Return()


OUTPUT_NAME = "FM1-NINJA.bin"
IDENTIFIER_HEADER = Path(env.subst("$PROJECT_DIR")) / "src" / "development_build.h"


def development_identifier():
    prefix = '#define FM1_DEVELOPMENT_BUILD_IDENTIFIER "'
    for line in IDENTIFIER_HEADER.read_text(encoding="utf-8").splitlines():
        stripped = line.strip()
        if stripped.startswith(prefix) and stripped.endswith('"'):
            identifier = stripped[len(prefix):-1]
            if identifier:
                return identifier
    raise RuntimeError("FM-1 NINJA development build identifier is missing")


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def files_equal(first, second):
    if first.stat().st_size != second.stat().st_size:
        return False
    with first.open("rb") as first_handle, second.open("rb") as second_handle:
        while True:
            first_chunk = first_handle.read(1024 * 1024)
            second_chunk = second_handle.read(1024 * 1024)
            if first_chunk != second_chunk:
                return False
            if not first_chunk:
                return True


def export_application_binary(target, source, env):
    identifier = development_identifier()
    firmware = Path(env.subst("$BUILD_DIR/${PROGNAME}.bin"))
    if not firmware.is_file() or firmware.stat().st_size == 0:
        raise RuntimeError(
            "FM-1 NINJA export requires a complete application firmware.bin"
        )

    desktop = Path.home() / "Desktop"
    destination = desktop / OUTPUT_NAME
    desktop.mkdir(parents=True, exist_ok=True)

    temporary_path = None
    try:
        with tempfile.NamedTemporaryFile(
            dir=desktop, prefix=f".{OUTPUT_NAME}.", suffix=".tmp", delete=False
        ) as temporary:
            temporary_path = Path(temporary.name)
            with firmware.open("rb") as firmware_handle:
                shutil.copyfileobj(firmware_handle, temporary, 1024 * 1024)
            temporary.flush()
            os.fsync(temporary.fileno())

        source_hash = sha256(firmware)
        if not files_equal(firmware, temporary_path):
            raise RuntimeError("FM-1 NINJA staged output does not match firmware.bin")

        os.replace(temporary_path, destination)
        temporary_path = None

        if not files_equal(firmware, destination):
            raise RuntimeError("FM-1 NINJA output byte verification failed")
        destination_hash = sha256(destination)
        if destination_hash != source_hash:
            raise RuntimeError("FM-1 NINJA output SHA-256 verification failed")

        print(f"FM-1 NINJA binary: {destination}")
        print(f"FM-1 NINJA SHA-256: {destination_hash}")
        print(f"FM-1 NINJA development build: {identifier}")
    finally:
        if temporary_path is not None:
            try:
                temporary_path.unlink()
            except FileNotFoundError:
                pass


firmware_bin = "$BUILD_DIR/${PROGNAME}.bin"
export_target = env.Alias("fm1_ninja_export", firmware_bin, export_application_binary)
env.AlwaysBuild(export_target)
env.Default(export_target)