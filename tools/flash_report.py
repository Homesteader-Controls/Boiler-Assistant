#!/usr/bin/env python3
"""Report flash use per source file and library from a GNU ld map file.

    python tools/flash_report.py build/fw.map [--top 30]

Build with a map to get one:

    arduino-cli compile --fqbn arduino:renesas_uno:unor4wifi \
        --build-path build --build-property "compiler.c.elf.extra_flags=-Wl,-Map,build/fw.map" \
        BoilerAssistant_3_3_Total_Domination

Counts the input sections the linker kept in flash (.text, .rodata, and the
flash copy of .data), so it shows what each file really costs after unused
code is dropped.
"""
import argparse
import collections
import re
from pathlib import PurePath

FLASH_SECTIONS = (".text", ".rodata", ".data", ".ARM.extab", ".ARM.exidx")
# " .text.name   0x00004000   0x1a4 path/file.o" (the name may sit alone on the line before)
ENTRY = re.compile(r"^\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S.*)$")
SECTION = re.compile(r"^ (\.[^\s]+)(?:\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S.*))?$")


def owner(path):
    """Group an object path by sketch file, library or core."""
    path = path.replace("\\", "/")
    archive = re.match(r"(.*\.a)\((.*)\)$", path)
    if archive:
        lib, member = archive.groups()
        name = PurePath(lib).name
        return f"toolchain/{name}" if "arm-none-eabi" in lib or name.startswith("lib") else f"core/{member}"
    parts = path.split("/")
    if "sketch" in parts:
        return "sketch/" + parts[-1].removesuffix(".o")
    if "libraries" in parts:
        return "lib/" + parts[parts.index("libraries") + 1]
    if "core" in parts:
        return "core/" + parts[-1].removesuffix(".o")
    return path


def parse(map_text):
    sizes = collections.Counter()
    in_map = False
    pending = None
    for line in map_text.splitlines():
        if line.startswith("Linker script and memory map"):
            in_map = True
            continue
        if not in_map:
            continue
        sec = SECTION.match(line)
        if sec:
            name, _addr, size, path = sec.groups()
            if size is None:
                pending = name
                continue
            pending = None
        elif pending:
            entry = ENTRY.match(line)
            name, size, path = pending, entry and entry.group(2), entry and entry.group(3)
            pending = None
            if not entry:
                continue
        else:
            continue
        if name.startswith(FLASH_SECTIONS) and int(size, 16) and path.endswith((".o", ")")):
            sizes[owner(path)] += int(size, 16)
    return sizes


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("map")
    ap.add_argument("--top", type=int, default=30)
    args = ap.parse_args()
    sizes = parse(open(args.map, encoding="utf-8", errors="replace").read())
    groups = collections.Counter()
    for name, size in sizes.items():
        groups[name.split("/")[0]] += size
    print("By group:", ", ".join(f"{g} {s:,}" for g, s in groups.most_common()))
    print(f"Total counted: {sum(sizes.values()):,} bytes\n")
    for name, size in sizes.most_common(args.top):
        print(f"{size:>8,}  {name}")


if __name__ == "__main__":
    main()
