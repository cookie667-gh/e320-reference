"""Create a new FAT32 USB disk image with the x64 removable-media boot path."""
import argparse
from pathlib import Path
import struct
import subprocess

SECTOR = 512
FIRST_SECTOR = 2048
SECTORS = 131072


def populate(image, efi, partitioned=True, fat32=True):
    media = str(image)
    if partitioned:
        media += f"@@{FIRST_SECTOR * SECTOR}"
    with image.open("xb") as stream:
        if partitioned:
            mbr = bytearray(SECTOR)
            # One LBA FAT32 partition. Firmware loads the EFI file from the FAT volume.
            struct.pack_into("<B3sB3sII", mbr, 446, 0, bytes(3), 0x0C, b"\xfe\xff\xff",
                             FIRST_SECTOR, SECTORS - FIRST_SECTOR)
            mbr[510:] = b"\x55\xaa"
            stream.write(mbr)
        stream.truncate(SECTORS * SECTOR)
    format_args = ["mformat", "-i", media]
    if partitioned:
        format_args += ["-H", str(FIRST_SECTOR)]
    if fat32:
        format_args += ["-F"]
    subprocess.run([*format_args, "-v", "E320DIAG", "::"], check=True)
    subprocess.run(["mmd", "-i", media, "::/EFI", "::/EFI/BOOT"], check=True)
    subprocess.run(["mcopy", "-i", media, str(efi), "::/EFI/BOOT/BOOTX64.EFI"], check=True)
    return media


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("efi", type=Path)
    parser.add_argument("image", type=Path, help="output file must not already exist")
    args = parser.parse_args()
    populate(args.image, args.efi)
