"""Watch the actual OVMF HII export entry while the unmodified passive EFI runs."""

import json
import mmap
import re
import select
import socket
import struct
import subprocess


class Remote:
    def __init__(self, path, timeout):
        self.socket = socket.socket(socket.AF_UNIX)
        self.socket.settimeout(timeout)
        self.socket.connect(str(path))

    def close(self):
        self.socket.close()

    def send(self, command):
        data = command.encode("ascii")
        self.socket.sendall(b"$" + data + f"#{sum(data) % 256:02x}".encode())
        if self.socket.recv(1) != b"+":
            raise RuntimeError(f"QEMU did not acknowledge GDB command {command}")

    def receive(self):
        if self.socket.recv(1) != b"$":
            raise RuntimeError("missing QEMU GDB reply")
        response = bytearray()
        while (part := self.socket.recv(1)) != b"#":
            if not part:
                raise RuntimeError("truncated GDB reply")
            response += part
        checksum = self.socket.recv(2, socket.MSG_WAITALL)
        if int(checksum, 16) != sum(response) % 256:
            raise RuntimeError("bad GDB reply checksum")
        self.socket.sendall(b"+")
        return response.decode("ascii")

    def command(self, command):
        self.send(command)
        return self.receive()

    def breakpoint(self, address, enabled=True):
        response = self.command(f"{'Z' if enabled else 'z'}1,{address:x},1")
        if response != "OK":
            raise RuntimeError(f"QEMU rejected execution breakpoint at {address:#x}: {response}")

    def check_running(self):
        if select.select([self.socket], [], [], 0)[0]:
            raise RuntimeError(f"OVMF stopped during the inventory with export breakpoint armed: {self.receive()}")


def list_call_anchor(efi, symbols):
    assembly = subprocess.check_output(
        ["objdump", "-d", "-Mintel", "--disassemble=Collect", str(symbols)], text=True,
    )
    sites = re.findall(r"^\s*([0-9a-f]+):.*\bcall\s+QWORD PTR \[[a-z0-9]+\+0x18\]", assembly, re.M)
    if not sites:
        raise RuntimeError("cannot find the X64 ListPackageLists call in Collect")
    call = int(sites[0], 16)
    data = efi.read_bytes()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise RuntimeError("expected an X64 EFI PE image")
    sections = struct.unpack_from("<H", data, pe + 6)[0]
    optional = struct.unpack_from("<H", data, pe + 20)[0]
    for index in range(sections):
        entry = pe + 24 + optional + index * 40
        _, rva, size, offset = struct.unpack_from("<IIII", data, entry + 8)
        if rva + 32 <= call < rva + size - 32:
            site = offset + call - rva
            return data[site - 32:site + 32]
    raise RuntimeError("the debug symbol address does not match the passive EFI")


def read_guest_ram(qmp, destination, size, timeout):
    with socket.socket(socket.AF_UNIX) as control:
        control.settimeout(timeout)
        control.connect(str(qmp))
        with control.makefile("rwb") as channel:
            if "QMP" not in json.loads(channel.readline()):
                raise RuntimeError("missing QMP greeting")
            for name, args in (
                ("qmp_capabilities", {}), ("stop", {}),
                ("pmemsave", {"val": 0, "size": size, "filename": str(destination.resolve())}),
            ):
                channel.write(json.dumps({"execute": name, "arguments": args}).encode() + b"\n")
                channel.flush()
                while message := channel.readline():
                    response = json.loads(message)
                    if "event" in response:
                        continue
                    if "return" not in response:
                        raise RuntimeError(f"QMP {name}: {response}")
                    break
                else:
                    raise RuntimeError(f"QMP disconnected during {name}")


def arm_watch(args, guest, memory_size):
    """Stop at a known List call, then watch the Export slot from the same vtable."""
    anchor = list_call_anchor(args.efi, args.watch_hii_export)
    ram = args.work / "private-guest-ram.bin"
    try:
        read_guest_ram(args.work / "control.sock", ram, memory_size, args.timeout)
        with ram.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as memory:
            sites = []
            offset = memory.find(anchor)
            while offset != -1 and len(sites) < 8:
                sites.append(offset + 32)
                offset = memory.find(anchor, offset + 1)
    finally:
        ram.unlink(missing_ok=True)
    if not sites or offset != -1:
        raise RuntimeError("unexpected number of exact passive EFI callsite matches in guest RAM")

    remote = Remote(args.work / "watch.sock", args.timeout)
    try:
        remote.command("qSupported")
        remote.command("?")
        for site in sites:
            remote.breakpoint(site)
        guest.stdin.write(b"s")
        guest.stdin.flush()
        stop = remote.command("c")
        if not stop.startswith(("S05", "T05")):
            raise RuntimeError(f"no ListPackageLists breakpoint hit: {stop}")
        registers = bytes.fromhex(remote.command("g"))
        this, package_type = struct.unpack_from("<QQ", registers, 2 * 8)  # RCX and RDX on X64.
        rip = struct.unpack_from("<Q", registers, 16 * 8)[0]
        if rip not in sites or package_type & 0xFF:
            raise RuntimeError("the guest stopped outside the identified HII ListPackageLists(ALL) call")
        # EFI_HII_DATABASE_PROTOCOL: List at +0x18 and Export at +0x20.
        listing, export = struct.unpack("<QQ", bytes.fromhex(remote.command(f"m{this + 0x18:x},10")))
        if not 0 < listing < memory_size or not 0 < export < memory_size or listing == export:
            raise RuntimeError("invalid List/Export entries in guest HII Database vtable")
        for site in sites:
            remote.breakpoint(site, enabled=False)
        remote.breakpoint(export)
        remote.send("c")
        print("PASS reached HII ListPackageLists callsite; OVMF ExportPackageLists entry watch armed")
        return remote
    except BaseException:
        remote.close()
        raise
