#!/usr/bin/env python3
"""Read existing E320 PE/TE files and optional saved VM reports on the host."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
from uuid import UUID

GUIDS = {
    "HiiDatabase": UUID("ef9fc172-a1b2-4693-b327-6d32fc416042"),
    "HiiString": UUID("0fd96974-23aa-4cdc-b9cb-98d17750322a"),
    "HiiPackageList": UUID("6a1ee763-d47a-43b4-aabe-ef1de2ab56fc"),
    "ReadyToBoot": UUID("7ce88fb3-4bd7-4679-87a8-a8d8dee50d2b"),
}
DB = "SystemHiiDatabaseDxe.efi"
ADVANCED = "PlatformSetupAdvancedDxe.efi"
BROWSER = "SystemFormBrowser2Dxe.efi"
FRAMEWORK = "SystemFrameworkHiiDatabaseDxe.efi"
EXPORTS = (0x2BAB, 0x2D63, 0x3192, 0x361A, 0x3A59, 0x3C16, 0x3EAC, 0x41CD)
REGISTRATIONS = {BROWSER: (0x4721,), FRAMEWORK: (0x113C, 0x116E, 0x119B, 0x11C8, 0x11F9)}
INSTRUCTION = re.compile(r"^\s*([0-9a-f]+):\s*([^\s].*)$")
SLOT_28 = re.compile(r"^call\s+QWORD PTR \[[a-z0-9]+\+0x28\]$")
STACK_ARG = re.compile(r"^mov\s+(?:DWORD|QWORD) PTR \[rsp\+0x20\],(0x[0-9a-f]+)$")


def disassemble(path):
    result = subprocess.run(
        ["objdump", "-d", "-Mintel", "--no-show-raw-insn", str(path.resolve())],
        env={**os.environ, "LC_ALL": "C"}, check=True, capture_output=True, text=True,
    )
    return [(int(match[1], 16), " ".join(match[2].split()))
            for line in result.stdout.splitlines() if (match := INSTRUCTION.match(line))]


def instructions_before(instructions, address, count, after=0):
    index = next(i for i, (rva, _) in enumerate(instructions) if rva == address)
    return instructions[max(0, index - count):index + after + 1]


def show(instructions, address, before=0, after=0):
    for rva, instruction in instructions_before(instructions, address, before, after):
        # Drop symbol annotations, which can differ between objdump versions.
        print(f"  0x{rva:05X} {instruction.split(' # ', 1)[0]}")


def report_vm(path):
    report = json.loads(path.read_bytes())
    hii = report["hii"]
    tables = report["system"]["configuration_tables"]
    snapshot = any(item["present"] and UUID(item["guid"]) == GUIDS["HiiDatabase"] for item in tables)
    saved = sum("file" in item for item in hii["lists"])
    skipped = sum(item.get("export") == "not-called" for item in hii["lists"])
    forms_packages = sum(package["type"] == 2 for item in hii["lists"]
                         for package in item.get("packages", []))
    print(f"  {report['profile']}: lists={len(hii['lists'])} forms_handles={hii['forms_count']} "
          f"files={saved} not_called={skipped} forms_packages={forms_packages} "
          f"hii_snapshot_guid_present={str(snapshot).lower()}")
    print(f"  report SHA-256 {hashlib.sha256(path.read_bytes()).hexdigest()}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("modules", type=Path, help="directory of existing extracted EFI modules")
    parser.add_argument("--fl1", type=Path, help="optional original FL1 for a SHA-256 check")
    parser.add_argument("--vm-report", type=Path, action="append", default=[],
                        help="optional existing report.json; print aggregate HII results only")
    args = parser.parse_args()
    files = sorted(path for path in args.modules.iterdir()
                   if path.is_file() and path.suffix.lower() in {".efi", ".te"})
    hits = {name: [] for name in GUIDS}
    key_data = {}
    for path in files:
        data = path.read_bytes()
        for name, guid in GUIDS.items():
            if guid.bytes_le in data:
                hits[name].append(path)
        if path.name in (DB, ADVANCED, BROWSER, FRAMEWORK):
            key_data[path.name] = data
    missing = {DB, ADVANCED, BROWSER, FRAMEWORK} - key_data.keys()
    if missing:
        parser.error(f"missing named extraction modules: {', '.join(sorted(missing))}")

    print("E320 HII export static audit")
    if args.fl1:
        print(f"Original FL1 SHA-256 {hashlib.sha256(args.fl1.read_bytes()).hexdigest()}")
    print(f"Corpus: {sum(path.suffix.lower() == '.efi' for path in files)} PE-named files, "
          f"{sum(path.suffix.lower() == '.te' for path in files)} TE-named files")
    for name, guid in GUIDS.items():
        print(f"GUID literals ({name}, {guid}): {len(hits[name])} modules")
    for name, data in key_data.items():
        print(f"{name} SHA-256 {hashlib.sha256(data).hexdigest()}")

    print("\nLenovo HII database and HII string vtable RVAs")
    for base, count in ((0x348, 11), (0x320, 5)):
        for slot, method in enumerate(struct.unpack_from(f"<{count}Q", key_data[DB], base)):
            print(f"  file 0x{base + slot * 8:03X} slot +0x{slot * 8:02X} -> RVA 0x{method:X}")

    print("\nAdvanced PE resource directory")
    pe = struct.unpack_from("<I", key_data[ADVANCED], 0x3C)[0]
    if key_data[ADVANCED][pe:pe + 4] != b"PE\0\0" or key_data[ADVANCED][pe + 24:pe + 26] != b"\x0b\x02":
        parser.error("Advanced image is not the expected PE32+")
    resource_rva, resource_size = struct.unpack_from("<II", key_data[ADVANCED], pe + 24 + 112 + 16)
    print(f"  RVA 0x{resource_rva:X}, size 0x{resource_size:X}")

    print("\nLenovo export capacity checks and callback dispatch")
    db_instructions = disassemble(args.modules / DB)
    for address in EXPORTS:
        show(db_instructions, address, before=8)
    for address in (0x4F96, 0x4FFA, 0x500E, 0x29A8):
        show(db_instructions, address, before=2, after=2)

    print("\nManually identified registration callsites (verify protocol pointer and event dataflow)")
    for name, sites in REGISTRATIONS.items():
        print(name)
        instructions = disassemble(args.modules / name)
        for address in sites:
            show(instructions, address, before=9)

    print("\nHeuristic only: +0x28 indirect calls in modules with the HII DB GUID literal")
    print("  The slot alone does not identify a protocol. The 18-instruction window")
    print("  only reports stack immediates, missing values sourced from registers.")
    for path in hits["HiiDatabase"]:
        if path.suffix.lower() != ".efi":
            continue
        instructions = disassemble(path)
        slots = [rva for rva, inst in instructions if SLOT_28.fullmatch(inst)]
        candidates = []
        for address in slots:
            for _, instruction in instructions_before(instructions, address, 18)[:-1]:
                if match := STACK_ARG.fullmatch(instruction):
                    candidates.append(f"0x{address:X}:{match[1]}")
        print(f"  {path.name}: calls={len(slots)} immediates={','.join(candidates) or '-'}")

    if args.vm_report:
        print("\nExisting VM report aggregates (no firmware execution)")
        for report in args.vm_report:
            report_vm(report)


if __name__ == "__main__":
    main()
