#!/usr/bin/env python3
"""Verify unmodified retail CompuServe reference archives across 6 eras (1985–1999)."""
import hashlib
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DL = os.path.join(ROOT, "reference", "downloads")
EXT = os.path.join(ROOT, "reference", "extracted", "unpacked")

ARCHIVES = [
    {
        "name": "Vidtex_Copy.dsk",
        "era": "CompuServe VIDTEX v4.1 (Apple II ProDOS, Feb 1985)",
        "sha1": "c054452461bbf13128df4b7b8be16248dc1aeb3f",
        "sha256": "de6f6cbcdbc3b2650db69caa9251aa2dc667c6ebc5d40d093459b67fd6e800ca",
        "required": [
            os.path.join("vidtex-a2", "VIDTEX.II"),
            os.path.join("vidtex-a2", "VIDTEX.SYSTEM"),
        ],
    },
    {
        "name": "WINCIM-v1.4.zip",
        "era": "CompuServe Information Manager for Windows 1.4 (1995, Win16 NE)",
        "sha1": "7875c83bd32e8524a05ca59b9096395961a59212",
        "sha256": "275c33c9312e823ec742e2718319d3ad606d236c4dff8ab28112ba52cc3a3e9f",
        "required": [
            os.path.join("wincim-1.4", "WINCIM.EXE"),
            os.path.join("wincim-1.4", "FC210.DLL"),
            os.path.join("wincim-1.4", "GOCSERVE.EXE"),
        ],
    },
    {
        "name": "Compuserve_2.0.1.zip",
        "era": "WinCIM 2.0.1 (March 1995, Win16 NE + CCTC230)",
        "sha1": "83553746930d7463fb9ff2f8e9f2283c7297dabf",
        "sha256": "c458b649e5a3618453aa0b4bc941dd23e79a03b78dea4230b70c012715e9d491",
        "required": [
            os.path.join("wincim-2.0.1", "WINCIM.EXE"),
            os.path.join("wincim-2.0.1", "CCTC230.DLL"),
            os.path.join("wincim-2.0.1", "FC210.DLL"),
            os.path.join("wincim-2.0.1", "GTB230.DLL"),
            os.path.join("wincim-2.0.1", "CID.EXE"),
            os.path.join("wincim-2.0.1", "GOCSERVE.EXE"),
        ],
    },
    {
        "name": "NETLNCH.zip",
        "era": "CompuServe NetLauncher / SPRY AIR Mosaic v1.00.c6.07 (1995)",
        "sha1": "b830141f738a51ce904d04640aee2f2341641e82",
        "sha256": "d6f9e440ccc52cfaf55e380c3dce6d3e3d56ece4f2c955e1076589abcb8288fe",
        "required": [
            os.path.join("netlnch", "AIRMOS.EXE"),
            os.path.join("netlnch", "CID.EXE"),
            os.path.join("netlnch", "CCTCID.DLL"),
        ],
    },
    {
        "name": "CompuServe301and25.iso",
        "era": "CompuServe 3.0.1 (CSi Win32 PE, Nov 1996) & WinCIM 2.5",
        "sha1": "8cc73d18cb26c3a381bdd01db6fe2ffc5b45a47f",
        "sha256": "e8714d109c56f17ff2386a2efc2baf5e873c96d9204395192d43d39f22bf138b",
        "required": [
            os.path.join("cs-3.0.1", "CS3.EXE"),
            os.path.join("cs-3.0.1", "CS3COR.DLL"),
            os.path.join("cs-3.0.1", "cctn240c.dll"),
            os.path.join("cs-3.0.1", "GTBN240C.DLL"),
            os.path.join("cs-3.0.1", "FCFOLD32.DLL"),
            os.path.join("cs-3.0.1", "CSIRAS.DLL"),
            os.path.join("cs-3.0.1", "CSMEDIA2.DLL"),
            os.path.join("cs-3.0.1", "FORMCB.DLL"),
            os.path.join("cs-3.0.1", "TERMIN.DLL"),
            os.path.join("cs-3.0.1", "K.EXE"),
            os.path.join("wincim-2.5", "WINCIM.EXE"),
            os.path.join("wincim-2.5", "CCT240C.DLL"),
        ],
    },
    {
        "name": "CompuServe2.6-Disk1.img",
        "era": "CompuServe 2.6 for Windows 3.1 Disk 1/4 (1998, Win16 NE Peak)",
        "sha1": "2f4fb3ba4259ec7a15b63bab8f1539fd183dacb0",
        "sha256": "4e0a83c96b3b1cdb0a1be0e94a3a291d8572e6fb6ea52b15e473abd122c4f9bf",
        # WINCIM.EXE and CCT240C.DLL are on disks 2 to 4, which are not among these archives.
        "required": [
            os.path.join("cs-2.6", "FC210.DLL"),
            os.path.join("cs-2.6", "GOCSERVE.EXE"),
            os.path.join("cs-2.6", "CIMICONS.DLL"),
        ],
    },
    {
        "name": "SetupCS2000.exe",
        "era": "CompuServe 2000 Version 5.0 Rev 28.44a (1999, Win32 PE AOL Bridge)",
        "sha1": "d36cc04bc0744eea5e7748637b80b3787fc8cdd5",
        "sha256": "84e95106be70a312c68dd2fbae69ca5827ffd1326167a795d64644f357d27da5",
        "required": [
            os.path.join("cs2000-5.0", "files", "cs.exe"),
            os.path.join("cs2000-5.0", "files", "wcs2000.exe"),
            os.path.join("cs2000-5.0", "files", "comm.dll"),
            os.path.join("cs2000-5.0", "files", "csddial.dll"),
            os.path.join("cs2000-5.0", "files", "dragman.dll"),
        ],
    },
]


def hash_file(path: str):
    h1, h2 = hashlib.sha1(), hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            buf = f.read(1024 * 1024)
            if not buf:
                break
            h1.update(buf)
            h2.update(buf)
    return h1.hexdigest(), h2.hexdigest()


def main() -> int:
    verified = 0
    for item in ARCHIVES:
        zpath = os.path.join(DL, item["name"])
        if not os.path.isfile(zpath):
            print(f"[MISSING] {item['name']} ({item['era']})")
            return 1
        sha1, sha256 = hash_file(zpath)
        if sha1 != item["sha1"] or sha256 != item["sha256"]:
            print(f"[HASH FAIL] {item['name']}: sha1={sha1} sha256={sha256}")
            return 2
        missing = [r for r in item["required"] if not os.path.isfile(os.path.join(EXT, r))]
        if missing:
            print(f"[EXTRACT MISSING] {item['name']}: {', '.join(missing)}")
            return 3
        print(f"[PASS] {item['name']:26s} | {item['era']} ({len(item['required'])} binaries)")
        verified += 1
    print(f"ALL {verified}/{len(ARCHIVES)} CompuServe retail baselines verified cleanly.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
