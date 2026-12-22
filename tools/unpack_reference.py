#!/usr/bin/env python3
"""Unpack the original archives for study. Nothing from them is run, and the results must never be committed.

    tools/unpack_reference.py [reference directory]

Put the archives named in verify_reference.py into reference/downloads/ first. Their contents end up in
reference/extracted/unpacked/, where that script and check_export_parity.py look for them. Git ignores
the whole folder. Needs 7z (p7zip-full) for the disk and CD images and libdynamite0 for InstallShield.
"""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib

import prodos
import unpack_ishield
import verify_reference


def write(folder: str, name: str, data: bytes) -> None:
    path = os.path.join(folder, unpack_ishield.safe_name(name))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def seven_zip(archive: str, folder: str, *parts: str) -> None:
    subprocess.run(["7z", "x", "-y", "-o" + folder, archive, *parts], check=True, stdout=subprocess.DEVNULL)


def install_shield(source: str, target: str) -> None:
    """Unpacks every InstallShield archive in `source`, whatever its name, and adds the loose files."""
    loose = []
    for name in sorted(os.listdir(source)):
        path = os.path.join(source, name)
        if os.path.isfile(path) and not unpack_ishield.unpack_file(path, target):
            loose.append(name)
    for name in loose:  # The installer's own SETUP.EXE does not replace a file of the program.
        if not os.path.exists(os.path.join(target, name)):
            with open(os.path.join(source, name), "rb") as f:
                write(target, name, f.read())


def apple_disk(archive: str, target: str) -> None:
    with open(archive, "rb") as f:
        _, files = prodos.read_volume(f.read())
    for name, _, data in files:
        write(target, name, data)


def wise(archive: str, target: str) -> None:
    """Wise installer: a script, then the files, each one deflated. The script names offsets, size and CRC-32."""
    with open(archive, "rb") as f:
        data = f.read()
    overlay = 0x1280 + 0x3A00
    script = zlib.decompressobj(-15).decompress(data[overlay + 0x13BC:])
    payload = overlay + 0x1A8E5
    found = 0
    for at in range(len(script) - 47):
        # WORD, start, end, date, time, size, 20 bytes, CRC, name. The CRC proves that it is an entry.
        start, end = struct.unpack_from("<II", script, at + 2)
        size = struct.unpack_from("<I", script, at + 14)[0]
        if not 0 <= start < end <= len(data) - payload or not 0 < size < 1 << 26 or end - start > size + 1000:
            continue
        stop = script.find(b"\0", at + 42, at + 400)
        name = script[at + 42:stop].decode("latin1") if stop > 0 else ""
        if not name or not name.isprintable():
            continue
        try:
            raw = zlib.decompressobj(-15).decompress(data[payload + start:payload + end], size + 1)
        except zlib.error:
            continue
        if len(raw) != size or zlib.crc32(raw) != struct.unpack_from("<I", script, at + 38)[0]:
            continue
        # "%MAINDIR%\sub\file.dll": the first part stands for a folder on the user's computer.
        parts = name.replace("\\", "/").split("/")
        if len(parts) > 1 and parts[0].startswith("%"):
            parts = parts[1:]
        write(target, "/".join(parts).replace("%", ""), raw)
        found += 1
    if not found:
        raise RuntimeError("No files were found in the Wise installer.")


def unpack(name: str, archive: str, out: str, work: str) -> None:
    if name.endswith(".zip"):
        with zipfile.ZipFile(archive) as z:
            z.extractall(work)
    if name == "Vidtex_Copy.dsk":
        apple_disk(archive, os.path.join(out, "vidtex-a2"))
    elif name == "WINCIM-v1.4.zip":
        install_shield(os.path.join(work, "WINCIM"), os.path.join(out, "wincim-1.4"))
    elif name == "Compuserve_2.0.1.zip":
        for disk in ("WinCIM_disk1", "WinCIM_disk2"):
            seven_zip(os.path.join(work, disk + ".img"), os.path.join(work, disk))
            install_shield(os.path.join(work, disk), os.path.join(out, "wincim-2.0.1"))
    elif name == "NETLNCH.zip":
        install_shield(work, os.path.join(out, "netlnch"))
    elif name == "CompuServe301and25.iso":
        seven_zip(archive, work, "QUICKCD/CIM/*")
        cim = os.path.join(work, "QUICKCD", "CIM")
        install_shield(cim, os.path.join(out, "cs-3.0.1"))
        install_shield(os.path.join(cim, "WINCIM"), os.path.join(out, "wincim-2.5"))
    elif name == "CompuServe2.6-Disk1.img":
        seven_zip(archive, work)
        install_shield(work, os.path.join(out, "cs-2.6"))
    elif name == "SetupCS2000.exe":
        wise(archive, os.path.join(out, "cs2000-5.0", "files"))


def main() -> int:
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(verify_reference.ROOT, "reference")
    if not shutil.which("7z"):
        print("7z is not installed. On Debian and Ubuntu: apt install p7zip-full", file=sys.stderr)
        return 2
    for item in verify_reference.ARCHIVES:
        name = item["name"]
        archive = os.path.join(root, "downloads", name)
        if not os.path.isfile(archive):
            print(f"Skipping {name}, which is not in reference/downloads/.")
            continue
        if verify_reference.hash_file(archive) != (item["sha1"], item["sha256"]):
            print(f"Skipping {name}: this is not the file that verify_reference.py describes.")
            continue
        with tempfile.TemporaryDirectory() as work:
            unpack(name, archive, os.path.join(root, "extracted", "unpacked"), work)
        print(f"Unpacked {name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
