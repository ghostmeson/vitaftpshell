#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Generate the independent package-header expectations for test_pkg_header.

The C builder is compared against this script's hashlib output, so a wrong
HMAC construction cannot pass by agreeing with itself.

    python3 tools/test/fixtures/install/make_head_bin_expected.py
    python3 tools/test/fixtures/install/make_head_bin_expected.py --check
"""

import argparse
import hashlib
import pathlib
import struct
import sys

REPO = pathlib.Path(__file__).resolve().parents[4]
TEMPLATE = REPO / "tools" / "install" / "head.bin"
FULL_SFO = pathlib.Path(__file__).resolve().parent / "full.sfo"
HERE = pathlib.Path(__file__).resolve().parent

HEADER_SIZE = 1072
CONTENT_ID_OFFSET = 0x30
CONTENT_ID_MAX = 48


def fpkg_hmac(data):
    digest = hashlib.sha1(data).digest()
    block = bytearray(64)
    block[0:8] = digest[4:12]
    block[8:16] = digest[4:12]
    block[16:20] = digest[12:16]
    block[20] = digest[16]
    block[21] = digest[1]
    block[22] = digest[2]
    block[23] = digest[3]
    block[24:32] = block[16:24]
    return hashlib.sha1(bytes(block)).digest()[:16]


def sfo_string(data, key):
    magic, _version, keyofs, valofs, count = struct.unpack_from(
        "<IIIII", data, 0)
    if magic != 0x46535000:
        raise SystemExit("full.sfo has the wrong magic")
    for i in range(count):
        nameofs, _type, size, _max, dataofs = struct.unpack_from(
            "<HHIII", data, 20 + i * 16)
        name = data[keyofs + nameofs :].split(b"\x00", 1)[0]
        if name.decode("utf-8") != key:
            continue
        value = data[valofs + dataofs : valofs + dataofs + size]
        return value.split(b"\x00", 1)[0].decode("utf-8")
    return ""


def build_expected():
    template = bytearray(TEMPLATE.read_bytes())
    if len(template) != HEADER_SIZE:
        raise SystemExit(f"template is {len(template)} bytes")

    content_id = sfo_string(FULL_SFO.read_bytes(), "CONTENT_ID")
    encoded = content_id.encode("utf-8")[: CONTENT_ID_MAX - 1]
    template[CONTENT_ID_OFFSET : CONTENT_ID_OFFSET + CONTENT_ID_MAX] = (
        encoded + b"\x00" * (CONTENT_ID_MAX - len(encoded))
    )

    length = struct.unpack_from(">I", template, 0xD0)[0]
    template[length : length + 16] = fpkg_hmac(template[:length])

    offset = struct.unpack_from(">I", template, 0x8)[0]
    length = struct.unpack_from(">I", template, 0x10)[0]
    hmac_at = struct.unpack_from(">I", template, 0xD4)[0]
    hmac = fpkg_hmac(template[offset : offset + length - 64])
    template[hmac_at : hmac_at + 16] = hmac

    length = struct.unpack_from(">I", template, 0xE8)[0]
    template[length : length + 16] = fpkg_hmac(template[:length])

    return bytes(template)


def fixtures():
    return {
        "head_bin.expected": build_expected(),
        "pkg_hmac_abc.bin": fpkg_hmac(b"abc"),
    }


def main(argv):
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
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
        print("stale package-header fixtures: " + ", ".join(stale),
              file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
