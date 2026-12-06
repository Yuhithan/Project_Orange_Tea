#!/usr/bin/env python3

import argparse
import re
import shutil
from pathlib import Path


SYSCALLS = {
    "exit": 1,
    "write": 2,
    "read": 0x1000,
    "openat": 0x1001,
    "close": 0x1002,
    "mmap": 0x1003,
    "munmap": 0x1004,
    "brk": 0x1005,
    "getpid": 0x1006,
    "clock_gettime": 0x1007,
    "poll": 0x1008,
    "set_thread_area": 0x1009,
    "exit_group": 0x100A,
    "set_tid_address": 0x100B,
    "readv": 0x100C,
    "writev": 0x100D,
}

SYSCALL_DEFINE = re.compile(
    r"^(#define\s+__NR_([A-Za-z0-9_]+)\s+)([0-9]+)(\s*)$"
)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", required=True, type=Path)
    parser.add_argument("--destination", required=True, type=Path)
    parser.add_argument("--overlay", required=True, type=Path)
    args = parser.parse_args()

    shutil.copytree(
        args.source,
        args.destination,
        dirs_exist_ok=True,
        ignore=shutil.ignore_patterns(".git", "obj", "config.mak"),
    )

    for source in args.overlay.rglob("*"):
        if source.is_file():
            relative = source.relative_to(args.overlay)
            destination = args.destination / relative
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, destination)

    syscall_header = (
        args.destination / "arch" / "x86_64" / "bits" / "syscall.h.in"
    )
    transformed = []
    found = set()
    for line in syscall_header.read_text().splitlines():
        match = SYSCALL_DEFINE.match(line)
        if match:
            name = match.group(2)
            original_number = int(match.group(3))
            number = SYSCALLS.get(name, 0x10000 + original_number)
            line = f"{match.group(1)}{number}{match.group(4)}"
            found.add(name)
        transformed.append(line)
    missing = SYSCALLS.keys() - found
    if missing:
        raise SystemExit(
            "musl syscall table lacks required names: "
            + ", ".join(sorted(missing))
        )
    syscall_header.write_text("\n".join(transformed) + "\n")


if __name__ == "__main__":
    main()
