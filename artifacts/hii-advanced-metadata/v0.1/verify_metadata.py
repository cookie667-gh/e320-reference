#!/usr/bin/env python3
"""Verify static Lenovo Advanced metadata evidence from existing extraction files."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import runpy
import struct
from uuid import UUID

ARTIFACTS = Path(__file__).resolve().parents[2]
ADVANCED = "PlatformSetupAdvancedDxe.efi"
BROWSER = "SystemFormBrowser2Dxe.efi"
DATABASE = "SystemHiiDatabaseDxe.efi"
PRIVATE = UUID("821d8b77-246d-4e96-8e10-3467d56ab1ba")
ALTERNATE = UUID("f5261e18-f373-40ba-87fd-7f1c300cbbff")
FORMSET = UUID("78d3bc87-78a3-4996-b813-1844050889f7")
FFS = UUID("cfef94c4-4167-466a-8893-8779459dfa86")
HASHES = {
    ADVANCED: "8cb314596358995db698d20a36d1ba046a141aade86242650e312136b7a1ed6a",
    BROWSER: "eef775343b6f23b06f57ceccddaba71425f0c87e60c6c06a6c6daded1d6bcb8b",
    DATABASE: "aec24b7bbcd936983935177bef7462f04db1d726045f4c2ef206dd40ba1197b6",
}

SITES = {
    ADVANCED: {
        0x3B88A: "# 0x3fe48",        # original ImageHandle
        0x3B948: "[rax+0x98]",       # HandleProtocol(LoadedImage)
        0x3B8FA: "[r9+0x40]",        # AllocatePool
        0x3BD70: "xor ebx,ebx",
        0x3BDC5: "esi,[rbx+0x2]",
        0x3BDD6: "# 0x2f0",
        0x3BE03: "# 0x40258",
        0x3BE1D: "# 0x40260",
        0x3BE2A: "call QWORD PTR [rax]",
        0x3BE54: "edi,0x10",
        0x3BE66: "DWORD PTR [rax],edi",
        0x3BE68: "WORD PTR [rax+0x4],si",
        0x3BE6C: "WORD PTR [rax+0x6],bx",
        0x3BE70: "# 0x40260",
        0x3BE77: "# 0x40258",
        0x3BE81: "QWORD PTR [rax+0x8],rdx",
        0x3BE8C: "# 0x2e0",
        0x3BE96: "[r10+0x80]",
        0x3CDA2: "[rax+0x80]",
        0x3F183: "[r10+0x80]",
    },
    DATABASE: {
        0x26A1: "[rbx+0x20]",
        0x26A9: "QWORD PTR [rbx+0x18],rsi",
        0x4A6E: "QWORD PTR [rbx+0x10],r13",
        0x4AAF: "QWORD PTR [rdi],rax",
        0x5658: "QWORD PTR [rax-0x8],rdx",
        0x5671: "QWORD PTR [rax-0x10]",
        0x5675: "QWORD PTR [r8],rax",
    },
    BROWSER: {
        0x78C4: "# 0x3810",
        0x78D2: "[rax+0x140]",
        0x78E5: "# 0x280",
        0x78FE: "rax,QWORD PTR [rax]",
        0x793A: "[rax+0x140]",
        0x79A4: "QWORD PTR [rax+0x8]",
        0x79A8: "QWORD PTR [rdx+rcx*8],rax",
        0x79C1: "WORD PTR [rax+0x6]",
        0x79CB: "WORD PTR [rax+0x4]",
        0x79D8: "call 0x71b0",
        0x79E7: "QWORD PTR [r11+rax*8],0x0",
        0x721C: "WORD PTR [rcx+0x22],ax",
        0x7241: "call 0x150c0",
        0x728B: "call 0x23d9c",
        0x740F: "QWORD PTR [rcx+0x30],rax",
        0x15128: "[rax+0x8]",
        0x1519F: "[rax+0x8]",
        0x1A40C: "call 0x150c0",
        0x8CD5: "call 0x4670",
        0x86E3: "[rax+0x50]",
    },
}


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def hits(data, literal):
    start = 0
    while (offset := data.find(literal, start)) >= 0:
        yield offset
        start = offset + 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("modules", type=Path, help="directory with the existing E320 PE/TE/DEPEX extraction")
    parser.add_argument("--fl1", type=Path, help="optional official E320 FL1 for a hash check")
    args = parser.parse_args()
    helper = runpy.run_path(str(ARTIFACTS / "hii-export/v0.1/static-audit.py"))
    blobs = {name: (args.modules / name).read_bytes() for name in HASHES}

    print("E320 Advanced metadata static evidence")
    for name, data in blobs.items():
        digest = hashlib.sha256(data).hexdigest()
        require(digest == HASHES[name], f"unexpected PE SHA-256 for {name}: {digest}")
        print(f"{name} SHA-256 {digest}")

    model = json.loads((ARTIFACTS.parent / "results/advanced-viewer-v1.json").read_bytes())
    require(model["source"]["pe_sha256"] == HASHES[ADVANCED], "IFR references a different PE")
    if args.fl1:
        digest = hashlib.sha256(args.fl1.read_bytes()).hexdigest()
        require(digest == model["source"]["fl1_sha256"], "unexpected original FL1")
        print(f"Official FL1 SHA-256 {digest}")

    advanced = blobs[ADVANCED]
    browser = blobs[BROWSER]
    database = blobs[DATABASE]
    require(advanced[0x2E0:0x2F0] == PRIVATE.bytes_le, "metadata GUID mismatch")
    require(advanced[0x2F0:0x300] == advanced[0x2CBEA:0x2CBFA] == FORMSET.bytes_le,
            "package-list / FormSet GUID mismatch")
    require(model["package_list_guid"] == model["formset"]["guid"] == str(FORMSET).upper(),
            "offline IFR GUIDs mismatch")
    require(model["source"]["ffs_guid"] == str(FFS).upper()
            and advanced[0x3B290:0x3B2B4].decode("ascii").lower() == str(FFS), "FFS identity mismatch")
    require(struct.unpack_from("<Q", advanced, 0x298)[0] == 0x3B928, "constructor pointer mismatch")
    require(browser[0x3810:0x3820] == ALTERNATE.bytes_le, "alternate table GUID mismatch")
    require(browser[0x2E0:0x2F0] == bytes(16), "default table has no zero GUID terminator")
    require(PRIVATE.bytes_le not in browser[0x280:0x2E0], "Advanced occurs in the default table")
    require(struct.unpack_from("<Q", database, 0x348)[0] == 0x49B0
            and struct.unpack_from("<Q", database, 0x398)[0] == 0x5634, "HII method slots mismatch")
    title = model["formset"]["title_token"]
    require(title == "0x0002" and model["strings"]["en-US"][title] == "Advanced", "title token mismatch")
    print("PASS private GUID, package-list/FormSet IDs, FFS ID, constructor, DB slots and offline title")

    print("\nBrowser default table (PE offsets / RVAs)")
    for offset in range(0x280, 0x2F0, 0x10):
        print(f"  0x{offset:03X} {UUID(bytes_le=browser[offset:offset + 16])}")

    extensions = {".efi", ".te", ".depex"}
    files = sorted(path for path in args.modules.iterdir() if path.is_file() and path.suffix.lower() in extensions)
    print(f"\nGUID literal scan counts: {dict(sorted(Counter(path.suffix.lower() for path in files).items()))}")
    patterns = {}
    for label, guid in (("advanced-private", PRIVATE), ("alternate-table", ALTERNATE)):
        text = str(guid)
        patterns.update({
            (label, "little-endian"): guid.bytes_le,
            (label, "network-order"): guid.bytes,
            (label, "ascii"): text.encode(),
            (label, "utf16-le"): text.encode("utf-16-le"),
            (label, "data1-le"): guid.bytes_le[:4],
        })
    for path in files:
        data = path.read_bytes()
        for (label, encoding), literal in patterns.items():
            source = data.lower() if encoding in ("ascii", "utf16-le") else data
            for offset in hits(source, literal):
                print(f"  {label} {encoding} {path.name} 0x{offset:X}")

    for module, sites in SITES.items():
        print(f"\n{module} selected instructions (PE RVAs)")
        instructions = dict(helper["disassemble"](args.modules / module))
        for rva, anchor in sites.items():
            instruction = instructions.get(rva, "")
            require(anchor in instruction, f"{module} 0x{rva:X}: expected {anchor!r}, found {instruction!r}")
            print(f"  0x{rva:05X} {instruction}")
        if module in (ADVANCED, BROWSER):
            addr = 0x2E0 if module == ADVANCED else 0x3810
            xrefs = [rva for rva, inst in instructions.items() if inst.endswith(f"# 0x{addr:x}")]
            print(f"  RIP-relative annotations to 0x{addr:X}: " + ", ".join(f"0x{rva:X}" for rva in xrefs))


if __name__ == "__main__":
    main()
