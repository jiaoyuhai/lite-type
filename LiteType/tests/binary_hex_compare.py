#!/usr/bin/env python3
"""
通用二进制十六进制 dump / compare 工具。

用法:
    python binary_hex_compare.py --dump file.bin
    python binary_hex_compare.py left.bin right.bin
    python binary_hex_compare.py left.bin right.bin --context 32 --limit 4
"""

from __future__ import annotations

import argparse
import pathlib
import sys


def read_bytes(path: str) -> bytes:
    return pathlib.Path(path).read_bytes()


def format_hex_line(data: bytes, offset: int, width: int = 16) -> str:
    chunk = data[offset : offset + width]
    hex_part = " ".join(f"{value:02X}" for value in chunk)
    ascii_part = "".join(chr(value) if 32 <= value <= 126 else "." for value in chunk)
    return f"{offset:08X}  {hex_part:<47}  {ascii_part}"


def dump_bytes(data: bytes) -> list[str]:
    return [format_hex_line(data, offset) for offset in range(0, len(data), 16)]


def diff_offsets(left: bytes, right: bytes) -> list[int]:
    limit = min(len(left), len(right))
    offsets: list[int] = []
    for idx in range(limit):
        if left[idx] != right[idx]:
            offsets.append(idx)
    if len(left) != len(right):
        offsets.extend(range(limit, max(len(left), len(right))))
    return offsets


def window_lines(data: bytes, center: int, context: int) -> list[str]:
    start = max(0, center - context)
    end = min(len(data), center + context + 1)
    line_start = (start // 16) * 16
    line_end = ((end + 15) // 16) * 16
    return [format_hex_line(data, offset) for offset in range(line_start, line_end, 16)]


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Binary hex dump and compare helper")
    parser.add_argument("left", nargs="?", help="左侧文件，或在 --dump 模式下省略")
    parser.add_argument("right", nargs="?", help="右侧文件")
    parser.add_argument("--dump", dest="dump_file", help="仅输出指定文件的十六进制 dump")
    parser.add_argument("--context", type=int, default=16, help="首个差异点前后输出的上下文字节数")
    parser.add_argument("--limit", type=int, default=3, help="最多展示多少个差异窗口")
    return parser


def main(argv: list[str]) -> int:
    args = build_parser().parse_args(argv[1:])

    if args.dump_file:
        for line in dump_bytes(read_bytes(args.dump_file)):
            print(line)
        return 0

    if not args.left or not args.right:
        print("Usage: python binary_hex_compare.py <left> <right> [--context N] [--limit N]")
        print("   or: python binary_hex_compare.py --dump <file>")
        return 2

    left = read_bytes(args.left)
    right = read_bytes(args.right)
    offsets = diff_offsets(left, right)

    if not offsets:
        print(f"MATCH: {args.left} == {args.right} ({len(left)} bytes)")
        return 0

    print("DIFFERENT")
    print(f"Left size : {len(left)}")
    print(f"Right size: {len(right)}")
    print(f"Diff count: {len(offsets)}")

    for index, offset in enumerate(offsets[: args.limit], start=1):
        left_byte = left[offset] if offset < len(left) else None
        right_byte = right[offset] if offset < len(right) else None
        print(f"\nDiff #{index} at 0x{offset:08X}")
        print(f"Left byte : {left_byte:02X}" if left_byte is not None else "Left byte : <EOF>")
        print(f"Right byte: {right_byte:02X}" if right_byte is not None else "Right byte: <EOF>")
        print("Left window:")
        for line in window_lines(left, offset, args.context):
            print(line)
        print("Right window:")
        for line in window_lines(right, offset, args.context):
            print(line)

    if len(offsets) > args.limit:
        print(f"\n... truncated, total diffs: {len(offsets)}")
    return 1


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
