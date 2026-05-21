#!/usr/bin/env python3
"""
LVF binary compare helper.

Usage:
    python lvf_hex_dump_compare.py file1.bin file2.bin
"""

from __future__ import annotations

import pathlib
import sys


def read_bytes(path: str) -> bytes:
    return pathlib.Path(path).read_bytes()


def find_first_diff(left: bytes, right: bytes) -> int | None:
    limit = min(len(left), len(right))
    for idx in range(limit):
        if left[idx] != right[idx]:
            return idx
    if len(left) != len(right):
        return limit
    return None


def dump_window(data: bytes, offset: int, radius: int = 16) -> str:
    start = max(0, offset - radius)
    end = min(len(data), offset + radius)
    return " ".join(f"{b:02X}" for b in data[start:end])


def main(argv: list[str]) -> int:
    if len(argv) != 3:
        print("Usage: python lvf_hex_dump_compare.py <expected> <actual>")
        return 2

    expected_path, actual_path = argv[1], argv[2]
    expected = read_bytes(expected_path)
    actual = read_bytes(actual_path)
    diff = find_first_diff(expected, actual)

    if diff is None:
        print(f"OK: binary payloads match byte-for-byte ({len(expected)} bytes)")
        return 0

    expected_byte = expected[diff] if diff < len(expected) else None
    actual_byte = actual[diff] if diff < len(actual) else None

    print(f"Mismatch at offset 0x{diff:08X}")
    print(f"Expected size: {len(expected)}")
    print(f"Actual size  : {len(actual)}")
    print(f"Expected byte: {expected_byte:02X}" if expected_byte is not None else "Expected byte: <EOF>")
    print(f"Actual byte  : {actual_byte:02X}" if actual_byte is not None else "Actual byte  : <EOF>")
    print(f"Expected hex : {dump_window(expected, diff)}")
    print(f"Actual hex   : {dump_window(actual, diff)}")
    return 1


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
