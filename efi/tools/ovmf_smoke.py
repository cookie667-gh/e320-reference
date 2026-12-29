"""Boot the inspector under QEMU TCG with a private copy of OVMF variables."""
import argparse
from collections import Counter
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import time

from hii import analyze_report
from make_media import populate
from ovmf_hii_watch import arm_watch


def run_smoke(args):
    build = args.work.resolve()
    args.work = build
    memory_mib = 256
    build.mkdir(mode=0o700, parents=True, exist_ok=False)
    disk = build / "usb-fat.img"
    media = populate(disk, args.efi, partitioned=args.mbr, fat32=not args.fat16)
    nvram = build / "OVMF_VARS.fd"
    shutil.copyfile(args.vars, nvram)
    serial = build / "serial.log"
    command = [args.qemu, "-machine", "q35", "-accel", "tcg", "-m", str(memory_mib),
               "-nodefaults", "-display", "none", "-serial", "stdio", "-monitor", "none",
               "-no-reboot", "-nic", "none", "-drive", f"if=pflash,unit=0,format=raw,readonly=on,file={args.code}",
               "-drive", f"if=pflash,unit=1,format=raw,file={nvram}",
               "-drive", f"if=none,id=stick,format=raw,file={disk}"]
    if args.watch_hii_export:
        command += ["-qmp", f"unix:{build / 'control.sock'},server=on,wait=off",
                    "-gdb", f"unix:{build / 'watch.sock'},server=on,wait=off"]
    if args.qemu_data:
        command += ["-L", args.qemu_data]
    if args.non_usb:
        command += ["-device", "virtio-blk-pci,drive=stick,bootindex=1,romfile="]
    else:
        command += ["-device", "qemu-xhci", "-device", "usb-storage,drive=stick,bootindex=1"]
    if args.driver_fixtures:
        expected = b"E320_DRIVER_COMPLETE"
    elif args.non_usb:
        expected = b"E320_INSPECTOR_ERROR USB FAT boot volume rejected"
    else:
        expected = b"E320_INSPECTOR_COMPLETE"
    env = os.environ.copy()
    confirmed = False
    output = b""
    watch = None
    with serial.open("wb") as log, subprocess.Popen(command, stdin=subprocess.PIPE, stdout=log,
                                                     stderr=subprocess.STDOUT, env=env) as guest:
        deadline = time.monotonic() + args.timeout
        try:
            while time.monotonic() < deadline:
                if watch is not None:
                    watch.check_running()
                output = serial.read_bytes()
                if args.driver_fixtures and expected + b"\r\n" in output:
                    break
                if expected + b" " in output or expected + b":" in output:
                    # For reports, wait for the full, flushed console line before exiting.
                    if args.non_usb or b"report.json" in output[output.index(expected):]:
                        break
                if b"E320_INSPECTOR_ERROR" in output or b"E320_DRIVER_ERROR" in output:
                    raise RuntimeError(output[-2200:].decode(errors="replace"))
                if args.passive and not confirmed and b"Press S to save" in output:
                    if args.watch_hii_export:
                        watch = arm_watch(args, guest, memory_mib * 1024 * 1024)
                        deadline = time.monotonic() + args.timeout
                    else:
                        guest.stdin.write(b"s")
                        guest.stdin.flush()
                    confirmed = True
                if guest.poll() is not None:
                    raise RuntimeError(f"QEMU exited early, see {serial}")
                time.sleep(0.1)
            else:
                raise RuntimeError(f"timed out waiting for {expected!r}, see {serial}")
        finally:
            if guest.poll() is None:
                guest.send_signal(signal.SIGTERM)
                try:
                    guest.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    guest.kill()
                    guest.wait()
            if watch is not None:
                watch.close()

    if args.driver_fixtures:
        cases = [line.split(b" ", 1)[1].decode("ascii") for line in output.splitlines()
                 if line.startswith(b"E320_DRIVER_CASE ")]
        assert set(cases) == {
            "direct", "binding", "both", "neither", "conflict", "wrong-owner", "missing-target",
            "direct-with-missing-target", "null-binding", "null-image", "probe-error",
            *(f"path-{index}" for index in range(6)),
        } and len(cases) == 17
        print("PASS driver correlation fixtures:", ", ".join(cases))
        check_advanced_fixtures(output)
        return
    if args.non_usb:
        listing = subprocess.run(["mdir", "-i", media, "::/"], check=True, capture_output=True, text=True)
        assert "E320-0001" not in listing.stdout
        print("PASS non-USB boot rejected without a report directory")
        return
    subprocess.run(["mcopy", "-s", "-i", media, "::/E320-0001", str(build)], check=True)
    report_dir = build / "E320-0001"
    result = json.loads((report_dir / "report.json").read_text(encoding="utf-8"))
    assert result["system"]["cpu"]["vendor"]
    assert result["system"]["pci"]["items"]
    assert any(item.get("checksum_ok") for item in result["system"]["acpi"]["tables"])
    assert any(item.get("formatted_hex") for item in result["system"]["smbios"]["records"])
    assert any(item["guids"] for item in result["system"]["protocol_inventory"]["handles"])
    assert result["variables"]["complete"] and result["variables"]["items"]
    assert result["hii"]["database_status"]["code"] == "0x0000000000000000"
    assert result["hii"]["lists"]
    inventories = analyze_report(report_dir, build / "decoded")
    if args.watch_hii_export:
        assert watch is not None
        print("PASS passive report completed with zero hits at OVMF ExportPackageLists")
    check_inventory(result)
    if args.compare_hii_with:
        reference = json.loads(args.compare_hii_with.read_text(encoding="utf-8"))
        assert result["hii"] == reference["hii"], "the repeated HII inventory differs"
        print("PASS repeated HII inventory is identical")
    if args.passive:
        assert result["profile"] == "passive"
        assert all(not item.get("file") and item["export"] == "not-called" for item in result["hii"]["lists"])
        assert not list(report_dir.glob("*.bin"))
    else:
        assert result["profile"] == "ovmf-tcg-export"
        assert all(item.get("export_status", {}).get("message") == "Success" for item in result["hii"]["lists"])
        for inventory in inventories:
            firmware = inventory["capture"].get("packages", [])
            host = [{key: package[key] for key in ("offset", "type", "bytes")}
                    for package in inventory.get("packages", [])]
            assert firmware == host and firmware
        assert any(p.get("ifr_nodes") for inv in inventories for p in inv.get("packages", []))
        assert any(p.get("language") for inv in inventories for p in inv.get("packages", []))
    print("PASS", result["profile"], "PCI", len(result["system"]["pci"]["items"]),
          "ACPI", len(result["system"]["acpi"]["tables"]), "SMBIOS", len(result["system"]["smbios"]["records"]),
          "NVRAM", len(result["variables"]["items"]), "HII lists", len(inventories),
          "raw captures", len(list(report_dir.glob("*.bin"))))


def advanced_expected(status, *, inventory_id=None, instances=None, matches=None,
                      complete=True, lookup="success", interface="not-checked", reverse="not-checked"):
    return {
        "status": status, "inventory_id": inventory_id, "instance_count": instances, "match_count": matches,
        "inventory_complete": complete,
        "checks": {"protocol_lookup": lookup, "interface": interface, "hii_reverse": reverse},
    }


def check_advanced_fixtures(output):
    expected = {
        "absent": advanced_expected("not-found", instances=0, lookup="not-found"),
        "confirmed": advanced_expected("confirmed", inventory_id=1, instances=1, matches=1,
                                       interface="valid", reverse="match"),
        "unknown-hii": advanced_expected("unmatched", instances=1, matches=0, interface="valid"),
        "multiple-publishers": advanced_expected("ambiguous", instances=2),
        "bad-pointer": advanced_expected("unresolved", instances=1, interface="unreadable"),
        "reverse-error": advanced_expected("unresolved", instances=1, matches=1,
                                           interface="valid", reverse="error"),
        "duplicate-rows": advanced_expected("ambiguous", instances=1, matches=2, interface="valid"),
        "wrong-owner": advanced_expected("unresolved", instances=1, matches=1,
                                         interface="valid", reverse="different-efi-handle"),
        "partial-inventory": advanced_expected("unresolved", instances=1, matches=0,
                                                complete=False, interface="valid"),
        "bad-layout": advanced_expected("unresolved", instances=1, interface="invalid-layout"),
        "null-hii": advanced_expected("unresolved", instances=1, interface="null-hii-handle"),
        "lookup-error": advanced_expected("unresolved", lookup="error"),
        "interface-error": advanced_expected("unresolved", instances=1, interface="error"),
        "null-reverse-owner": advanced_expected("unresolved", instances=1, matches=1,
                                                interface="valid", reverse="no-efi-handle"),
    }
    observed = {}
    for line in output.splitlines():
        if line.startswith(b"E320_ADVANCED_CASE "):
            _, name, payload = line.decode("ascii").split(" ", 2)
            assert name not in observed
            observed[name] = json.loads(payload)
    # Exact canonical comparison rejects extra fields and non-boolean flag types.
    assert json.dumps(observed, sort_keys=True) == json.dumps(expected, sort_keys=True)
    print("PASS Lenovo Advanced fixtures (sanitized JSON):", ", ".join(observed))


def check_inventory(report):
    hii = report["hii"]
    assert hii["inventory_version"] == 2 and not hii["truncated"]
    assert not hii["type_only_handles_observed"]
    if report["profile"] == "passive":
        assert hii["lenovo_advanced"] == advanced_expected("not-found", instances=0, lookup="not-found")
        print("PASS stock OVMF reports Lenovo Advanced protocol absent")
    entries = hii["lists"]
    assert hii["observed_handle_count"] == len(entries)
    assert all(entry["all_member"] for entry in entries)
    assert [entry["id"] for entry in entries] == list(range(len(entries)))
    queries = {query["type"]: query for query in hii["package_type_queries"]}
    assert set(queries) == {0, 1, 2, 4, 5, 6, 7, 8, 9, 10}
    assert queries[0]["handle_count"] == len(entries)
    assert hii["forms_count"] == sum(entry["forms"] is True for entry in entries) > 0
    assert any(4 in entry["package_types"] for entry in entries)
    assert any(0x08 in entry["package_types"] for entry in entries)
    assert not queries[1]["attempted"] and queries[1]["handle_count"] is None
    assert queries[1]["reason"] == "guid-selector-required"
    for code, query in queries.items():
        if code == 1:
            continue
        assert query["attempted"]
        if code and query["handle_count"] is not None:
            assert query["handle_count"] == sum(code in entry["package_types"] for entry in entries)
    links = Counter()
    image_ids = set()
    for entry in entries:
        assert set(entry["package_types"]) <= queries.keys() - {0, 1}
        assert entry["forms"] == (2 in entry["package_types"])
        association = entry["driver_association"]
        if association["state"] == "database-associated":
            assert {probe["name"] for probe in association["protocols"]} == {
                "driver_binding", "component_name", "component_name_2", "device_path", "loaded_image",
                "loaded_image_device_path", "package_list",
            }
        else:
            assert association["protocols"] is None
            assert entry["config_access_interface_nonnull"] is None
        link = association["image_association"]
        links[link["state"]] += 1
        if association["state"] != "database-associated":
            assert link == {"state": "not-probed"}
        elif link["state"] == "confirmed":
            assert link["via"] in {"associated-handle", "driver-binding", "both"}
            assert isinstance(link["image_id"], int) and link["image_id"] >= 0
            assert link["image_path_kind"] in {
                "other", "not-supplied", "unverified", "unreadable", "firmware-file", "advanced-firmware-file",
            }
            image_ids.add(link["image_id"])
        else:
            assert link["state"] in {"unavailable", "unresolved", "ambiguous"}
            assert link["image_id"] is None and link["reason"]
    assert image_ids == set(range(len(image_ids))) and image_ids
    assert links["unavailable"] and links["not-probed"]
    print("PASS OVMF HII image associations:", dict(sorted(links.items())), "unique images", len(image_ids))
    assert any(entry["driver_association"]["state"] == "database-associated" for entry in entries)
    assert any(probe["name"] == "database" and probe["interface_nonnull"] for probe in hii["protocols"])
    for name in ("database_snapshot", "config_snapshot"):
        snapshot = hii["sources"][name]
        observed = [item for item in report["system"]["configuration_tables"] if item["guid"] == snapshot["guid"]]
        assert snapshot["contents"] == "not-inspected" and snapshot["scan_complete"]
        assert snapshot["matches_observed"] == len(observed)
        assert snapshot["nonnull_observed"] == sum(item["present"] for item in observed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", default="qemu-system-x86_64")
    parser.add_argument("--qemu-data")
    parser.add_argument("--code", type=Path, required=True)
    parser.add_argument("--vars", type=Path, required=True)
    parser.add_argument("--efi", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True, help="new directory for disposable images and results")
    parser.add_argument("--timeout", type=int, default=75)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--passive", action="store_true")
    modes.add_argument("--non-usb", action="store_true")
    modes.add_argument("--driver-fixtures", action="store_true", help="run the dedicated resolver test EFI")
    parser.add_argument("--mbr", action="store_true")
    parser.add_argument("--fat16", action="store_true")
    parser.add_argument("--watch-hii-export", type=Path, metavar="PASSIVE_DEBUG_SYMBOLS",
                        help="watch the OVMF export entry with a QEMU execution breakpoint")
    parser.add_argument("--compare-hii-with", type=Path, metavar="REPORT_JSON",
                        help="require an identical HII section from a previous run")
    args = parser.parse_args()
    if args.watch_hii_export and not args.passive:
        parser.error("--watch-hii-export requires --passive")
    if args.compare_hii_with and not args.passive:
        parser.error("--compare-hii-with requires --passive")
    run_smoke(args)


if __name__ == "__main__":
    main()
