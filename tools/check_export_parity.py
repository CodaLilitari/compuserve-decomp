#!/usr/bin/env python3
"""Verify exact ordinal + name PE export-table parity for all 16 rebuilt CompuServe Win32 binaries (139/139).

    tools/check_export_parity.py [build directory, build-win32 by default]

It compares names and numbers only. docs/DECOMP_STATUS.md says which of the functions do something.
"""
import os
import sys
import pefile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CS3 = os.path.join(ROOT, "reference", "extracted", "unpacked", "cs-3.0.1")
CS2K = os.path.join(ROOT, "reference", "extracted", "unpacked", "cs2000-5.0", "files")

REF_MAP = {
    # CompuServe 3.0.1 (Nov 1996, Win32 PE)
    "gtbn240c.dll": os.path.join(CS3, "GTBN240C.DLL"),
    "csmedia2.dll": os.path.join(CS3, "CSMEDIA2.DLL"),
    "fcfold32.dll": os.path.join(CS3, "FCFOLD32.DLL"),
    "csiras.dll":   os.path.join(CS3, "CSIRAS.DLL"),
    "formcb.dll":   os.path.join(CS3, "FORMCB.DLL"),
    "news.dll":     os.path.join(CS3, "NEWS.DLL"),
    "termin.dll":   os.path.join(CS3, "TERMIN.DLL"),
    "dlgpp.dll":    os.path.join(CS3, "DLGPP.DLL"),
    "generl.dll":   os.path.join(CS3, "GENERL.DLL"),
    "raschk32.dll": os.path.join(CS3, "RASCHK32.DLL"),
    "smmccta.dll":  os.path.join(CS3, "SMMCCTA.DLL"),
    # CompuServe 2000 v5.0 (1999, Win32 PE)
    "dragman.dll":  os.path.join(CS2K, "dragman.dll"),
    "csddial.dll":  os.path.join(CS2K, "csddial.dll"),
    "iwengx32.dll": os.path.join(CS2K, "iwengx32.dll"),
    "sysres.dll":   os.path.join(CS2K, "csshare", "sysinfo", "sysres.dll"),
    "wcs2000.exe":  os.path.join(CS2K, "wcs2000.exe"),
}

BUILD_DIR = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build-win32")


def main() -> int:
    total = 0
    for dll, ref_path in REF_MAP.items():
        if not os.path.isfile(ref_path):
            print(f"[MISSING REF] {ref_path}")
            return 2
        our_path = os.path.join(BUILD_DIR, dll)
        if not os.path.isfile(our_path):
            print(f"[MISSING BUILD] {our_path}")
            return 3
        ref = pefile.PE(ref_path, fast_load=False)
        our = pefile.PE(our_path, fast_load=False)
        ref_exp = sorted((s.ordinal, s.name.decode("latin1") if s.name else "") for s in ref.DIRECTORY_ENTRY_EXPORT.symbols)
        our_exp = sorted((s.ordinal, s.name.decode("latin1") if s.name else "") for s in our.DIRECTORY_ENTRY_EXPORT.symbols)
        if ref_exp != our_exp:
            print(f"[FAIL] {dll}:")
            ref_s, our_s = set(ref_exp), set(our_exp)
            print("  MISSING:", sorted(ref_s - our_s)[:15])
            print("  EXTRA:  ", sorted(our_s - ref_s)[:15])
            return 1
        print(f"[PASS] {dll:15s}: {len(our_exp):2d}/{len(ref_exp):2d} exact ordinal+name exports")
        total += len(our_exp)
    print(f"ALL {len(REF_MAP)} CompuServe Win32 files verified ({total}/{total} exports match 100%).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
