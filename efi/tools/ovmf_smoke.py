"""Boot the inspector under QEMU TCG with a private copy of OVMF variables."""
import argparse
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import time

from hii import analyze_report
from make_media import populate


def run_smoke(args):
    build = args.work
    build.mkdir(parents=True, exist_ok=False)
    disk = build / "usb-fat.img"
    media = populate(disk, args.efi, partitioned=args.mbr, fat32=not args.fat16)
    nvram = build / "OVMF_VARS.fd"
    shutil.copyfile(args.vars, nvram)
    serial = build / "serial.log"
    command = [args.qemu, "-machine", "q35", "-accel", "tcg", "-m", "256",
               "-nodefaults", "-display", "none", "-serial", "stdio", "-monitor", "none",
               "-no-reboot", "-nic", "none", "-drive", f"if=pflash,unit=0,format=raw,readonly=on,file={args.code}",
               "-drive", f"if=pflash,unit=1,format=raw,file={nvram}",
               "-drive", f"if=none,id=stick,format=raw,file={disk}"]
    if args.qemu_data:
        command += ["-L", args.qemu_data]
    if args.non_usb:
        command += ["-device", "virtio-blk-pci,drive=stick,bootindex=1,romfile="]
    else:
        command += ["-device", "qemu-xhci", "-device", "usb-storage,drive=stick,bootindex=1"]
    expected = b"E320_INSPECTOR_ERROR USB FAT boot volume rejected" if args.non_usb else b"E320_INSPECTOR_COMPLETE"
    env = os.environ.copy()
    confirmed = False
    with serial.open("wb") as log, subprocess.Popen(command, stdin=subprocess.PIPE, stdout=log,
                                                     stderr=subprocess.STDOUT, env=env) as guest:
        deadline = time.monotonic() + args.timeout
        try:
            while time.monotonic() < deadline:
                output = serial.read_bytes()
                if expected + b" " in output or expected + b":" in output:
                    # For reports, wait for the full, flushed console line before exiting.
                    if args.non_usb or b"report.json" in output[output.index(expected):]:
                        break
                if b"E320_INSPECTOR_ERROR" in output:
                    raise RuntimeError(output[-2200:].decode(errors="replace"))
                if args.passive and not confirmed and b"Press S to save" in output:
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
    parser.add_argument("--mbr", action="store_true")
    parser.add_argument("--fat16", action="store_true")
    run_smoke(parser.parse_args())


if __name__ == "__main__":
    main()
