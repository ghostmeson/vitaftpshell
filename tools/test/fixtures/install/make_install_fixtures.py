#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Generate the package-metadata fixtures for test_sfo and test_install.

The SFO (PSF) layout is the Vita package metadata format: a 20-byte header,
one 16-byte entry per key, a key table of NUL-terminated names, and a value
table. All integers are little-endian. The fixtures are deterministic; run
this script after changing a fixture and commit the binaries with it.

    python3 tools/test/fixtures/install/make_install_fixtures.py
    python3 tools/test/fixtures/install/make_install_fixtures.py --check
"""

import argparse
import io
import pathlib
import struct
import sys
import zipfile

SFO_MAGIC = 0x46535000
PSF_TYPE_STRING = 0x0204
HEADER = struct.Struct("<IIIII")
ENTRY = struct.Struct("<HHIII")

HERE = pathlib.Path(__file__).resolve().parent

FULL = {
    "TITLE": "Vita FTP Shell",
    "TITLE_ID": "HOMEBREW1",
    "APP_VER": "01.00",
    "CATEGORY": "gd",
    "CONTENT_ID": "HB0001-HOMEBREW1_00-0000000000000000",
}

INSTALLED = {
    "TITLE": "Vita FTP Shell",
    "TITLE_ID": "VFTPSHELL",
    "APP_VER": "01.00",
    "CATEGORY": "gd",
}

INSTALLED_HOMEBREW1 = {**FULL, "APP_VER": "01.00"}
UPDATED = {**FULL, "APP_VER": "02.00"}
SECOND = {**FULL, "TITLE": "Second Package", "TITLE_ID": "HOMEBREW2",
          "CONTENT_ID": "HB0001-HOMEBREW2_00-0000000000000000"}
SELF = {**FULL, "TITLE_ID": "VFTPSHELL",
        "CONTENT_ID": "HB0001-VFTPSHELL_00-0000000000000000"}


def build_vpk(sfo_fields, eboot, payload_size):
    """Build a deterministic VPK (a ZIP) with the package's required files."""
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as archive:
        def add(name, data):
            info = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, data)

        add("sce_sys/param.sfo", build_sfo(sfo_fields))
        add("eboot.bin", eboot)
        add("data/game.dat", bytes((i * 7) & 0xFF for i in range(payload_size)))
    return buf.getvalue()


def build_sfo(fields):
    """Build a valid SFO for an ordered key/value mapping."""
    names = list(fields.keys())
    values = [fields[name].encode("utf-8") + b"\x00" for name in names]

    key_table = b""
    key_offsets = []
    for name in names:
        key_offsets.append(len(key_table))
        key_table += name.encode("utf-8") + b"\x00"

    value_table = b""
    value_offsets = []
    for value in values:
        value_offsets.append(len(value_table))
        value_table += value

    entry_size = ENTRY.size * len(names)
    key_offset = HEADER.size + entry_size
    value_offset = key_offset + len(key_table)

    entries = b""
    for i, value in enumerate(values):
        entries += ENTRY.pack(key_offsets[i], PSF_TYPE_STRING, len(value),
                              len(value), value_offsets[i])

    header = HEADER.pack(SFO_MAGIC, 0x00000101, key_offset, value_offset,
                         len(names))
    return header + entries + key_table + value_table


def build_eboot(authid):
    data = bytearray(0x88)
    data[0:16] = b"\x00" * 16
    struct.pack_into("<Q", data, 0x80, authid)
    return bytes(data)


def fixtures():
    full = build_sfo(FULL)
    minimal = build_sfo(INSTALLED)
    bad_title = build_sfo({**FULL, "TITLE_ID": "vftpshell"})
    empty_title = build_sfo({**FULL, "TITLE": ""})
    missing_title = {k: v for k, v in FULL.items() if k != "TITLE"}
    missing_title = build_sfo(missing_title)
    truncated = full[: len(full) - 32]
    bad_offset = bytearray(full)
    struct.pack_into("<I", bad_offset, 8, len(full) + 64)

    eboot = build_eboot(0x2F00000000000002)

    return {
        "full.sfo": full,
        "minimal.sfo": minimal,
        "installed.sfo": build_sfo(INSTALLED),
        "installed-homebrew1.sfo": build_sfo(INSTALLED_HOMEBREW1),
        "self.sfo": build_sfo(SELF),
        "sample.vpk": build_vpk(FULL, eboot, 4096),
        "sample-update.vpk": build_vpk(UPDATED, eboot, 4096),
        "sample-batch.vpk": build_vpk(SECOND, eboot, 4096),
        "sample-self.vpk": build_vpk(SELF, eboot, 4096),
        "sample-cancel.vpk": build_vpk(FULL, eboot, 200 * 1024),
        "bad-title.sfo": bad_title,
        "empty-title.sfo": empty_title,
        "missing-title.sfo": missing_title,
        "truncated.sfo": truncated,
        "bad-offset.sfo": bytes(bad_offset),
        "eboot-standard.bin": build_eboot(0x2F00000000000002),
        "eboot-full.bin": build_eboot(0x2F00000000000001),
        "eboot-unknown.bin": build_eboot(0x2F00000000000003),
    }


def main(argv):
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true",
                        help="fail when a committed fixture is stale")
    args = parser.parse_args(argv)

    stale = []
    for name, data in fixtures().items():
        path = HERE / name
        if args.check:
            if not path.exists() or path.read_bytes() != data:
                stale.append(name)
        else:
            path.write_bytes(data)

    if stale:
        print("stale install fixtures: " + ", ".join(stale), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
