#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Regenerate the archive fixtures that test_decode reads (U6) and the
extraction job's fixtures (U8).

    python3 tools/test/fixtures/make_archives.py

Every name, size, and byte the tests assert is defined here, so the fixtures
and the expectations change together. The ZIP fixtures are byte-identical on a
rerun. `sample.7z` is a committed bsdtar artifact: its bytes depend on the
writer's libarchive version and the inputs' creation times, so this script is a
regeneration aid and the test only asserts its entries, never its bytes. The
encrypted fixtures are the same: their salts and timestamps depend on the
writer, and the committed files are the reference.
"""

import bz2
import gzip
import io
import os
import random
import struct
import subprocess
import tarfile
import tempfile
import zipfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
FIXED_TIME = (1980, 1, 1, 0, 0, 0)
ARCHIVE_PASSWORD = "vitaftpshell"
# Matches PATH_MAX_LEN in src/core/path.h: a stored path this long is refused
# by the core, and the scan reports its true length before truncating the copy.
PATH_MAX_LEN = 1024
# A 300-byte component is longer than FS_NAME_MAX but still fits the job's
# PATH_MAX_LEN path field; the card truncates it, the scan must not.
LONG_COMPONENT = "a" * 300


def write(name, data):
    path = os.path.join(HERE, name)
    with open(path, "wb") as handle:
        handle.write(data)
    print("%-18s %5d bytes" % (name, len(data)))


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
    print("%-18s %5d bytes" % (name, os.path.getsize(path)))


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


def write_zip64():
    """A stored entry whose local header carries the ZIP64 extra field.

    The payload is small; `force_zip64` is what makes the writer use the
    ZIP64 sizes, so the fixture exercises the reader's extra-field path
    without allocating a 4 GiB file.
    """
    path = os.path.join(HERE, "zip64.zip")
    info = zip_info("zip64.txt", zipfile.ZIP_STORED)
    with zipfile.ZipFile(path, "w") as archive:
        with archive.open(info, "w", force_zip64=True) as handle:
            handle.write(b"zip64 payload\n")
    print("%-18s %5d bytes" % ("zip64.zip", os.path.getsize(path)))


def write_corrupt_tar_gz():
    """A gzip stream truncated inside the second entry's body.

    The first entry is complete and reads; the second fails with libarchive's
    "Truncated tar archive" wording. A stream filter cannot resynchronise, so
    the scan's next call repeats the failure instead of finding later.txt.
    """
    rng = random.Random(20261203)
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w") as archive:
        entries = [
            ("good.txt", b"good stream entry\n"),
            ("big.bin", rng.randbytes(100000)),
            ("later.txt", b"later stream entry\n"),
        ]
        for name, payload in entries:
            info = tarfile.TarInfo(name)
            info.size = len(payload)
            info.mtime = 315532800
            archive.addfile(info, io.BytesIO(payload))
    packed = gzip.compress(raw.getvalue(), mtime=0)
    write("corrupt.tar.gz", packed[:int(len(packed) * 0.8)])


def _iso_both16(value):
    return struct.pack("<H", value) + struct.pack(">H", value)


def _iso_both32(value):
    return struct.pack("<I", value) + struct.pack(">I", value)


def _iso_record(name, extent, size, is_dir):
    flags = 0x02 if is_dir else 0
    record = bytearray()
    record += bytes([0, 0])
    record += _iso_both32(extent)
    record += _iso_both32(size)
    # 2018-01-01 00:00:00, 15-minute offset zero.
    record += bytes([118, 1, 1, 0, 0, 0, 0])
    record += bytes([flags, 0, 0])
    record += _iso_both16(1)
    record += bytes([len(name)])
    record += name
    if len(record) % 2:
        record += b"\x00"
    record[0] = len(record)
    return bytes(record)


def build_iso(entries):
    """Minimal ISO 9660 with one directory and one file.

    No host ISO writer is assumed: the primary volume descriptor, path tables,
    root directory, and file extents are laid out here so the fixture is
    deterministic and small.
    """
    sector = 2048
    dirs = {"": None}
    files = []
    for path, payload in entries:
        parts = path.rstrip("/").split("/")
        if payload is None:
            for i in range(1, len(parts) + 1):
                dirs.setdefault("/".join(parts[:i]), None)
        else:
            files.append((parts, payload))
            for i in range(1, len(parts)):
                dirs.setdefault("/".join(parts[:i]), None)

    dir_names = sorted(dirs)
    dir_lba = {}
    next_lba = 20
    for name in dir_names:
        dir_lba[name] = next_lba
        next_lba += 1
    file_lba = {}
    for parts, payload in files:
        key = "/".join(parts)
        file_lba[key] = next_lba
        next_lba += max(1, (len(payload) + sector - 1) // sector)
    total_sectors = next_lba

    path_entries = [("", 1, dir_lba[""])]
    for name in dir_names:
        if name == "":
            continue
        parent = "/".join(name.split("/")[:-1])
        path_entries.append((name.split("/")[-1], dir_lba[parent],
                             dir_lba[name]))
    path_table = bytearray()
    for name, parent, lba in path_entries:
        ident = b"\x00" if name == "" else name.encode("ascii")
        path_table += bytes([len(ident), 0])
        path_table += struct.pack("<I", lba)
        path_table += struct.pack(">H", parent)
        path_table += ident
        if len(ident) % 2:
            path_table += b"\x00"

    dir_data = {}
    for name in dir_names:
        children = []
        for child in dir_names:
            if child == name:
                continue
            if "/".join(child.split("/")[:-1]) == name:
                children.append(child)
        body = bytearray()
        body += _iso_record(b"\x00", dir_lba[name], sector, True)
        if name == "":
            body += _iso_record(b"\x01", dir_lba[name], sector, True)
        else:
            parent = "/".join(name.split("/")[:-1])
            body += _iso_record(b"\x01", dir_lba[parent], sector, True)
        for child in sorted(children):
            body += _iso_record(child.split("/")[-1].encode("ascii"),
                                dir_lba[child], sector, True)
        for parts, payload in files:
            key = "/".join(parts)
            if "/".join(parts[:-1]) == name:
                body += _iso_record(parts[-1].encode("ascii"), file_lba[key],
                                    len(payload), False)
        if len(body) > sector:
            raise SystemExit("ISO directory %s does not fit" % name)
        dir_data[name] = bytes(body) + b"\x00" * (sector - len(body))

    pvd = bytearray(sector)
    pvd[0] = 1
    pvd[1:6] = b"CD001"
    pvd[6] = 1
    pvd[8:40] = b" " * 32
    pvd[40:72] = b"VFTPSHELL".ljust(32)
    pvd[80:88] = _iso_both32(total_sectors)
    pvd[120:124] = _iso_both16(1)
    pvd[124:128] = _iso_both16(1)
    pvd[128:132] = _iso_both16(sector)
    pvd[132:140] = _iso_both32(len(path_table))
    pvd[140:144] = struct.pack("<I", 18)
    pvd[148:152] = struct.pack(">I", 19)
    pvd[156:190] = _iso_record(b"\x00", dir_lba[""], sector, True)
    pvd[190:318] = b" " * 128
    pvd[318:446] = b" " * 128
    pvd[446:574] = b" " * 128
    pvd[574:702] = b" " * 128
    pvd[702:739] = b" " * 37
    pvd[739:776] = b" " * 37
    pvd[776:813] = b" " * 37
    pvd[813:830] = b"0000000000000000\x00"
    pvd[830:847] = b"0000000000000000\x00"
    pvd[847:864] = b"0" * 16 + b"\x00"
    pvd[864:881] = b"0" * 16 + b"\x00"
    pvd[881] = 1
    pvd[883:1395] = b" " * 512

    term = bytearray(sector)
    term[0] = 255
    term[1:6] = b"CD001"
    term[6] = 1

    lpath = bytearray(sector)
    lpath[:len(path_table)] = path_table
    mpath = bytearray()
    for name, parent, lba in path_entries:
        ident = b"\x00" if name == "" else name.encode("ascii")
        mpath += bytes([len(ident), 0])
        mpath += struct.pack(">I", lba)
        mpath += struct.pack(">H", parent)
        mpath += ident
        if len(ident) % 2:
            mpath += b"\x00"
    mpath += b"\x00" * (sector - len(mpath))

    out = bytearray()
    out += b"\x00" * (16 * sector)
    out += bytes(pvd)
    out += bytes(term)
    out += bytes(lpath)
    out += bytes(mpath)
    for name in dir_names:
        if len(out) != dir_lba[name] * sector:
            raise SystemExit("ISO layout drifted at %s" % name)
        out += dir_data[name]
    for parts, payload in files:
        key = "/".join(parts)
        if len(out) != file_lba[key] * sector:
            raise SystemExit("ISO file layout drifted at %s" % key)
        sectors = max(1, (len(payload) + sector - 1) // sector)
        out += payload + b"\x00" * (sectors * sector - len(payload))
    return bytes(out)


def write_iso():
    write("sample.iso", build_iso([
        ("readme.txt", b"iso readme payload\n"),
        ("folder", None),
        ("folder/inner.txt", b"inner\n"),
    ]))


def _lha_crc16(data):
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            if crc & 1:
                crc = (crc >> 1) ^ 0xA001
            else:
                crc >>= 1
    return crc & 0xFFFF


def write_lha():
    """One stored LHA entry (method -lh0-, header level 0).

    The header-size byte counts the bytes after the size and checksum bytes,
    which is what libarchive's LHA reader adds two to.
    """
    payload = b"lha fixture\n"
    name = b"readme.txt"
    dos_time = ((2020 - 1980) << 25) | (1 << 21) | (1 << 16)
    header = bytearray()
    header += b"-lh0-"
    header += struct.pack("<I", len(payload))
    header += struct.pack("<I", len(payload))
    header += struct.pack("<I", dos_time)
    header += bytes([0x20, 0x00, len(name)])
    header += name
    header += struct.pack("<H", _lha_crc16(payload))
    checksum = sum(header) & 0xFF
    write("sample.lha", bytes([len(header), checksum]) + bytes(header) +
          payload)


def write_encrypted_zip():
    path = os.path.join(HERE, "aes256.zip")
    try:
        with tempfile.TemporaryDirectory() as work:
            with open(os.path.join(work, "secret.txt"), "wb") as handle:
                handle.write(b"aes secret payload\n")
            subprocess.run(
                ["7zz", "a", "-tzip", "-p" + ARCHIVE_PASSWORD,
                 "-mem=AES256", path, "secret.txt"],
                cwd=work, check=True, stdout=subprocess.DEVNULL)
        print("%-18s %5d bytes" % ("aes256.zip", os.path.getsize(path)))
    except (OSError, subprocess.CalledProcessError):
        print("aes256.zip         left as committed (7zz unavailable)")


def write_zipcrypto():
    path = os.path.join(HERE, "zipcrypto.zip")
    try:
        with tempfile.TemporaryDirectory() as work:
            with open(os.path.join(work, "secret.txt"), "wb") as handle:
                handle.write(b"aes secret payload\n")
            subprocess.run(
                ["zip", "-q", "-P", ARCHIVE_PASSWORD, path, "secret.txt"],
                cwd=work, check=True)
        print("%-18s %5d bytes" % ("zipcrypto.zip", os.path.getsize(path)))
    except (OSError, subprocess.CalledProcessError):
        print("zipcrypto.zip      left as committed (zip unavailable)")


def write_encrypted_7z():
    """Data-encrypted and header-encrypted 7z.

    `rar` is not assumed: 7z covers the same R27 refusal, and the test skips
    the RAR leg with a reason when no encrypted RAR fixture exists.
    """
    for name, extra in (("encrypted.7z", []),
                        ("encrypted-header.7z", ["-mhe=on"])):
        path = os.path.join(HERE, name)
        try:
            with tempfile.TemporaryDirectory() as work:
                with open(os.path.join(work, "secret.txt"), "wb") as handle:
                    handle.write(b"aes secret payload\n")
                subprocess.run(
                    ["7zz", "a", "-t7z", "-p" + ARCHIVE_PASSWORD] + extra +
                    [path, "secret.txt"],
                    cwd=work, check=True, stdout=subprocess.DEVNULL)
            print("%-18s %5d bytes" % (name, os.path.getsize(path)))
        except (OSError, subprocess.CalledProcessError):
            print("%-18s left as committed (7zz unavailable)" % name)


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
        print("%-18s %5d bytes" % ("sample.7z", os.path.getsize(path)))
    except (OSError, subprocess.CalledProcessError):
        print("sample.7z          left as committed (bsdtar unavailable)")


def write_scan_cancel():
    """96 traversal entries: one scan step, then a cancel before the write."""
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w") as archive:
        for i in range(96):
            info = tarfile.TarInfo("../skip%03d.txt" % i)
            info.size = 0
            info.mtime = 315532800
            archive.addfile(info)
    write("scan-cancel.tar.gz", gzip.compress(raw.getvalue(), mtime=0))


def write_corrupt_small_tar_gz():
    """A complete gzip whose tar stream is short inside its second entry.

    The first entry is complete and the second header declares 4 KiB but only
    1 KiB is present, so the scan returns both headers and the write pass stops
    after `good.txt`. The gzip itself is valid (a truncated gzip would fail
    before the first header), and the fixture is only a few hundred bytes.
    """
    raw = io.BytesIO()

    good = tarfile.TarInfo("good.txt")
    good.size = len(b"good stream entry\n")
    good.mtime = 315532800
    raw.write(good.tobuf(format=tarfile.USTAR_FORMAT))
    raw.write(b"good stream entry\n")
    raw.write(b"\x00" * (512 - (len(b"good stream entry\n") % 512)))

    big = tarfile.TarInfo("big.bin")
    big.size = 4096
    big.mtime = 315532800
    raw.write(big.tobuf(format=tarfile.USTAR_FORMAT))
    raw.write(b"\x00" * 1024)

    write("corrupt-small.tar.gz", gzip.compress(raw.getvalue(), mtime=0))


def write_extraction_fixtures():
    """The extraction job's fixtures (U8).

    The host fake filesystem caps one file's content at 256 KiB. The cancel
    entry is 100 KiB (one 64 KiB worker step leaves a part file) and the NO
    SPACE entry is 300 KiB, past the ceiling. Both deflate to almost nothing,
    so the archive stays tiny. A card selection and the single-root collapse
    reuse `single-root.zip`.
    """
    write("duplicate.zip", build_zip([
        ("dup.txt", b"first copy\n", 0),
        ("dup.txt", b"second copy\n", 0),
    ]))
    write("case-collision.zip", build_zip([
        ("README.TXT", b"upper copy\n", 0),
        ("readme.txt", b"lower copy\n", 0),
    ]))

    entries = [("f%02d.txt" % i, b"entry %02d\n" % i)
               for i in range(1, 12)]
    entries.append(("big.bin", b"\x00" * (100 * 1024)))
    entries.append(("after.txt", b"after\n"))
    write_zip("extract-cancel.zip", entries, zipfile.ZIP_DEFLATED)

    write_zip("extract-nospace.zip", [
        ("first.txt", b"first\n"),
        ("big.bin", b"\x00" * (300 * 1024)),
        ("after.txt", b"after\n"),
    ], zipfile.ZIP_DEFLATED)

    write_zip("extract-mismatch.zip", [
        ("thing.txt", b"file\n"),
        ("folder/", b""),
        ("folder/inner.txt", b"inner\n"),
        ("ok.txt", b"ok\n"),
    ], zipfile.ZIP_STORED)

    # More replacements than the prompt's 16-row list holds: the true total
    # and the replaced-byte sum must stay uncapped.
    write_zip("many-collisions.zip", [
        ("c%02d.txt" % i, b"x") for i in range(1, 21)
    ], zipfile.ZIP_STORED)

    write_scan_cancel()
    write_corrupt_small_tar_gz()
    write("notes.txt.gz", gzip.compress(b"stream payload\n", mtime=0))
    write("notes.txt.bz2", bz2.compress(b"stream payload\n"))
    # R4: a ZIP renamed to a stream suffix still lists its own entries; the
    # worker must refuse it instead of extracting the first one to the stem.
    write_zip("multi-entry.gz", [
        ("one.txt", b"one\n"),
        ("two.txt", b"two\n"),
    ], zipfile.ZIP_STORED)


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

    # U4's scan fixtures.
    write_zip("single-root.zip", [
        ("game/", b""),
        ("game/readme.txt", b"single root readme\n"),
        ("game/empty.bin", b""),
    ], zipfile.ZIP_STORED)
    write_zip("flat.zip", [
        ("readme.txt", b"flat readme\n"),
        ("notes.txt", b"flat notes\n"),
        (LONG_COMPONENT + "/deep.txt", b"deep\n"),
    ], zipfile.ZIP_STORED)
    write_zip("dirs-only.zip", [
        ("docs/", b""),
        ("docs/sub/", b""),
    ], zipfile.ZIP_STORED)
    write_zip("long-path.zip", [
        ("p" * PATH_MAX_LEN, b"x"),
    ], zipfile.ZIP_STORED)
    write("trav.zip", build_zip([
        ("../evil.txt", b"evil\n", 0),
        ("/abs.txt", b"abs\n", 0),
        ("ux0:evil.txt", b"volume\n", 0),
        ("a\\b.txt", b"backslash\n", 0),
        ("safe.txt", b"safe\n", 0),
    ]))
    write_zip64()
    write_corrupt_tar_gz()
    write_iso()
    write_lha()
    write_encrypted_zip()
    write_zipcrypto()
    write_encrypted_7z()
    write_7z()
    write_extraction_fixtures()


if __name__ == "__main__":
    main()
