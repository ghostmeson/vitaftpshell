#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Regenerate the archive fixtures that test_decode reads (U6).

    python3 tools/test/fixtures/make_archives.py

Every name, size, and byte the tests assert is defined here, so the fixtures
and the expectations change together. The ZIP fixtures are byte-identical on a
rerun. `sample.7z` is a committed bsdtar artifact: its bytes depend on the
writer's libarchive version and the inputs' creation times, so this script is a
regeneration aid and the test only asserts its entries, never its bytes.
"""

import os
import struct
import subprocess
import tempfile
import zipfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
FIXED_TIME = (1980, 1, 1, 0, 0, 0)


def write(name, data):
    path = os.path.join(HERE, name)
    with open(path, "wb") as handle:
        handle.write(data)
    print("%-14s %5d bytes" % (name, len(data)))


def zip_info(name, method):
    info = zipfile.ZipInfo(name, FIXED_TIME)
    info.create_system = 3
    if name.endswith("/"):
        info.external_attr = (0o40755 << 16) | 0x10
        info.compress_type = zipfile.ZIP_STORED
    else:
        info.external_attr = 0o100644 << 16
        info.compress_type = method
    return info


def write_zip(name, entries, method):
    path = os.path.join(HERE, name)
    with zipfile.ZipFile(path, "w") as archive:
        for entry_name, payload in entries:
            archive.writestr(zip_info(entry_name, method), payload)
    print("%-14s %5d bytes" % (name, os.path.getsize(path)))


def corrupt_deflated_entry(path, entry_name):
    """Overwrite one entry's compressed bytes, leaving the central directory."""
    with zipfile.ZipFile(path) as archive:
        info = archive.getinfo(entry_name)
    with open(path, "r+b") as handle:
        handle.seek(info.header_offset)
        header = handle.read(30)
        if header[:4] != b"PK\x03\x04":
            raise SystemExit("no local header for %s" % entry_name)
        name_len, extra_len = struct.unpack("<HH", header[26:30])
        handle.seek(info.header_offset + 30 + name_len + extra_len)
        handle.write(b"\xff" * info.compress_size)


def deflate(payload):
    packer = zlib.compressobj(9, zlib.DEFLATED, -15)
    return packer.compress(payload) + packer.flush()


def build_zip(entries):
    """Minimal ZIP writer; `entries` is (name, payload, method) in order."""
    body = bytearray()
    central = bytearray()
    for name, payload, method in entries:
        encoded = name.encode("utf-8")
        data = deflate(payload) if method == 8 else payload
        crc = zlib.crc32(payload) & 0xFFFFFFFF
        offset = len(body)
        body += struct.pack("<IHHHHHIIIHH", 0x04034B50, 20, 0, method, 0, 0,
                            crc, len(data), len(payload), len(encoded), 0)
        body += encoded + data
        central += struct.pack("<IHHHHHHIIIHHHHHII", 0x02014B50, 0x031E, 20,
                               0, method, 0, 0, crc, len(data), len(payload),
                               len(encoded), 0, 0, 0, 0, 0, offset)
        central += encoded
    end = struct.pack("<IHHHHIIH", 0x06054B50, 0, 0, len(entries),
                      len(entries), len(central), len(body), 0)
    return bytes(body + central + end)


def write_7z():
    """bsdtar is the only stdlib-free way to write the 7z fixture.

    The inputs and mtimes are pinned, but 7z records creation times that macOS
    cannot set, so a rerun is not byte-identical. The committed fixture is the
    reference; a host without bsdtar leaves it untouched.
    """
    path = os.path.join(HERE, "sample.7z")
    try:
        with tempfile.TemporaryDirectory() as work:
            os.mkdir(os.path.join(work, "folder"))
            with open(os.path.join(work, "readme.txt"), "wb") as handle:
                handle.write(b"seven zip fixture\n")
            with open(os.path.join(work, "folder", "inner.txt"), "wb") as handle:
                handle.write(b"inner\n")
            for name in ("readme.txt", "folder", "folder/inner.txt"):
                full = os.path.join(work, name)
                os.utime(full, (315532800, 315532800))
            subprocess.run(
                ["bsdtar", "--format", "7zip", "-cf", path, "readme.txt",
                 "folder"],
                cwd=work, check=True,
                env=dict(os.environ, TZ="UTC"))
        print("%-14s %5d bytes" % ("sample.7z", os.path.getsize(path)))
    except (OSError, subprocess.CalledProcessError):
        print("sample.7z      left as committed (bsdtar unavailable)")


def main():
    write_zip("preview.zip", [
        ("docs/", b""),
        ("docs/readme.txt", b"preview archive readme\n"),
        ("notes.txt", b"archive note\n"),
        ("empty.bin", b""),
    ], zipfile.ZIP_STORED)

    write_zip("broken.zip", [
        ("good.txt", b"good entry\n"),
        ("broken.txt", b"broken entry body\n"),
        ("later.txt", b"still listed\n"),
    ], zipfile.ZIP_DEFLATED)
    corrupt_deflated_entry(os.path.join(HERE, "broken.zip"), "broken.txt")

    # A valid empty archive: EOCD only. Listing it is a zero-entry success,
    # never the "unsupported" path a non-archive takes.
    write_zip("empty.zip", [], zipfile.ZIP_STORED)

    # Method 99 is not implemented by any reader. The directory still lists
    # the entry; reading it is the "compression the library cannot read" case
    # that a host libarchive without LZMA hits on an LZMA 7z.
    write("unknown-method.zip", build_zip([
        ("plain.txt", b"plain entry\n", 0),
        ("method99.bin", b"bytes no reader can inflate\n", 99),
    ]))

    # One byte over the card's per-entry cap. The stream is a real deflate of
    # 4 MiB + 1 zero bytes, so the header's size is honest; the reader refuses
    # it from the declared size and never inflates it.
    over = b"\x00" * (4 * 1024 * 1024 + 1)
    write("over-cap.zip", build_zip([
        ("over.bin", over, 8),
        ("small.txt", b"readable\n", 0),
    ]))

    write("not-an-archive.bin", b"VFTPSHELL: this is not an archive\n" * 4)
    write("sample.pkg", b"\x7fCNT" + b"\x00" * 28)
    write("malformed.7z", b"7z\xbc\xaf\x27\x1c" + b"\xff" * 32)
    write_7z()


if __name__ == "__main__":
    main()
