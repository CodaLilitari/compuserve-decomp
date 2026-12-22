#!/usr/bin/env python3
"""Multi-era CompuServe binary inspector: Apple II disks (ProDOS and DOS 3.3), 16-bit Win16 NE, and 32-bit Win32 PE."""
import os
import re
import struct
import sys

import prodos

try:
    import pefile
except ImportError:
    pefile = None


def extract_ascii_strings(data: bytes, min_len: int = 5):
    return [m.group(0).decode("ascii", "ignore") for m in re.finditer(rb"[\x20-\x7e]{%d,}" % min_len, data)]


def inspect_ne(path: str):
    data = open(path, "rb").read()
    if len(data) < 0x40 or data[:2] != b"MZ":
        return None
    ne_off = struct.unpack_from("<I", data, 0x3C)[0]
    if ne_off + 0x40 > len(data) or data[ne_off:ne_off + 2] != b"NE":
        return None

    (
        linker_ver, linker_rev, entry_off, entry_len, crc, flags, auto_ds,
        heap_sz, stack_sz, ip, cs, sp, ss, seg_cnt, mod_cnt, nonres_sz,
        seg_tbl, res_tbl, resname_tbl, modref_tbl, impname_tbl, nonres_off,
        movable_cnt, align_shift, res_cnt, target_os, other_flags,
        fastload_off, fastload_len, swap_area, exp_win_ver
    ) = struct.unpack_from("<BBHHIHHHHHHHHHHHHHHHH IHHHBBHHHH".replace(" ", ""), data, ne_off + 2)

    # Module reference table -> imported module names
    imp_mods = []
    for i in range(mod_cnt):
        name_off = struct.unpack_from("<H", data, ne_off + modref_tbl + i * 2)[0]
        pos = ne_off + impname_tbl + name_off
        if pos < len(data):
            nlen = data[pos]
            imp_mods.append(data[pos + 1:pos + 1 + nlen].decode("latin1", "replace"))

    def parse_name_table(start_off: int, limit: int = None):
        entries = []
        pos = start_off
        end = len(data) if limit is None else min(len(data), start_off + limit)
        while pos < end:
            nlen = data[pos]
            if nlen == 0:
                break
            name = data[pos + 1:pos + 1 + nlen].decode("latin1", "replace")
            if pos + 1 + nlen + 2 > end:
                break
            ordinal = struct.unpack_from("<H", data, pos + 1 + nlen)[0]
            entries.append((ordinal, name))
            pos += 1 + nlen + 2
        return entries

    res_names = parse_name_table(ne_off + resname_tbl)
    nonres_names = parse_name_table(nonres_off, nonres_sz) if nonres_off and nonres_sz else []

    # Segments
    shift = align_shift if align_shift else 9
    segments = []
    for i in range(seg_cnt):
        so, sl, sf, sm = struct.unpack_from("<HHHH", data, ne_off + seg_tbl + i * 8)
        segments.append({
            "index": i + 1,
            "file_off": so << shift,
            "length": 65536 if (sl == 0 and so != 0) else sl,
            "flags": sf,
            "type": "DATA" if (sf & 1) else "CODE",
            "min_alloc": sm,
        })

    # Resources summary
    res_types = {}
    rt_pos = ne_off + res_tbl
    if res_tbl < resname_tbl and rt_pos + 2 <= len(data):
        rshift = struct.unpack_from("<H", data, rt_pos)[0]
        p = rt_pos + 2
        while p + 8 <= len(data):
            tid, rcnt = struct.unpack_from("<HH", data, p)
            if tid == 0:
                break
            p += 8
            if tid & 0x8000:
                tname = f"RT_{tid & 0x7FFF}"
            else:
                np = rt_pos + tid
                tname = data[np + 1:np + 1 + data[np]].decode("latin1", "replace") if np < len(data) else hex(tid)
            res_types[tname] = res_types.get(tname, 0) + rcnt
            p += rcnt * 12

    return {
        "format": "Win16 NE",
        "path": path,
        "size": len(data),
        "is_dll": bool(flags & 0x8000),
        "linker": f"{linker_ver}.{linker_rev}",
        "expected_win": f"{exp_win_ver >> 8}.{exp_win_ver & 0xFF}",
        "module_name": res_names[0][1] if res_names else "",
        "description": nonres_names[0][1] if nonres_names else "",
        "exports": [(o, n) for (o, n) in res_names[1:] + nonres_names[1:] if o != 0],
        "imports": imp_mods,
        "segments": segments,
        "resources": res_types,
    }


def inspect_pe(path: str):
    if pefile is None:
        return None
    try:
        pe = pefile.PE(path, fast_load=False)
    except Exception:
        return None
    exports = []
    if hasattr(pe, "DIRECTORY_ENTRY_EXPORT"):
        for s in pe.DIRECTORY_ENTRY_EXPORT.symbols:
            exports.append((s.ordinal, s.name.decode("latin1", "replace") if s.name else ""))
    imports = []
    if hasattr(pe, "DIRECTORY_ENTRY_IMPORT"):
        for entry in pe.DIRECTORY_ENTRY_IMPORT:
            imports.append(entry.dll.decode("latin1", "replace"))
    ver_info = {}
    if hasattr(pe, "FileInfo"):
        for fi_list in pe.FileInfo:
            for fi in fi_list:
                if hasattr(fi, "StringTable"):
                    for st in fi.StringTable:
                        for k, v in st.entries.items():
                            ver_info[k.decode("latin1", "replace")] = v.decode("latin1", "replace")
    # Quick RTTI TypeDescriptor scan
    raw = open(path, "rb").read()
    rtti = sorted(set(m.group(0).decode("ascii", "ignore") for m in re.finditer(rb"\.\?AV[A-Za-z0-9_@]+@@", raw)))
    pdbs = sorted(set(m.group(0).decode("ascii", "ignore") for m in re.finditer(rb"[A-Za-z]:\\[^\x00\"<>|\r\n]{3,160}\.pdb", raw, re.I)))
    return {
        "format": "Win32 PE",
        "path": path,
        "size": os.path.getsize(path),
        "is_dll": bool(pe.is_dll()),
        "machine": hex(pe.FILE_HEADER.Machine),
        "timestamp": pe.FILE_HEADER.TimeDateStamp,
        "linker": f"{pe.OPTIONAL_HEADER.MajorLinkerVersion}.{pe.OPTIONAL_HEADER.MinorLinkerVersion}",
        "image_base": hex(pe.OPTIONAL_HEADER.ImageBase),
        "exports": exports,
        "imports": imports,
        "version_info": ver_info,
        "rtti_count": len(rtti),
        "rtti_sample": rtti[:25],
        "pdbs": pdbs,
    }


def inspect_apple2_dos33(path: str):
    data = open(path, "rb").read()
    if len(data) != 143360:
        return None
    # DOS 3.3: 35 tracks x 16 sectors x 256 bytes. VTOC at T17 S0.
    def sec(t, s):
        off = (t * 16 + s) * 256
        return data[off:off + 256]
    vtoc = sec(17, 0)
    cat_t, cat_s = vtoc[1], vtoc[2]
    dos_ver = vtoc[3]
    vol = vtoc[6]
    files = []
    ftypes = {0x00: "T", 0x01: "I", 0x02: "A", 0x04: "B", 0x08: "S", 0x10: "R", 0x20: "a", 0x40: "b"}
    seen = set()
    while 0 < cat_t < 35 and cat_s < 16 and (cat_t, cat_s) not in seen and len(seen) < 32:
        seen.add((cat_t, cat_s))
        sdata = sec(cat_t, cat_s)
        if len(sdata) < 256:
            break
        for i in range(7):
            e = sdata[0x0B + i * 35:0x0B + (i + 1) * 35]
            ts_t, ts_s, ftype = e[0], e[1], e[2]
            if ts_t == 0 or ts_t == 0xFF:
                continue
            locked = "*" if (ftype & 0x80) else " "
            ft = ftypes.get(ftype & 0x7F, f"0x{ftype:02X}")
            name = bytes(b & 0x7F for b in e[3:33]).decode("ascii", "replace").rstrip()
            sectors = struct.unpack_from("<H", e, 33)[0]
            files.append({"locked": locked, "type": ft, "name": name, "sectors": sectors, "ts": (ts_t, ts_s)})
        cat_t, cat_s = sdata[1], sdata[2]
    return {"format": "Apple II DOS 3.3", "dos_ver": dos_ver, "volume": vol, "files": files}


def main():
    if len(sys.argv) < 2:
        print("Usage: cis_inspect.py <file-or-dir>")
        return 1
    target = sys.argv[1]
    paths = []
    if os.path.isdir(target):
        for root, _, fnames in os.walk(target):
            for f in sorted(fnames):
                paths.append(os.path.join(root, f))
    else:
        paths.append(target)

    for p in paths:
        ext = os.path.splitext(p)[1].lower()
        if ext == ".dsk":
            with open(p, "rb") as f:
                volume = prodos.read_volume(f.read())
            if volume:
                print(f"[Apple II ProDOS] {p} (volume {volume[0]}, {len(volume[1])} files)")
                for name, kind, data in volume[1]:
                    print(f"  ${kind:02X} {len(data):6d}  {name}")
                continue
            info = inspect_apple2_dos33(p)
            if info:
                print(f"[Apple II DOS 3.3] {p} (DOS {info['dos_ver']}, Vol {info['volume']}, {len(info['files'])} files)")
                for f in info["files"]:
                    print(f"  {f['locked']}{f['type']} {f['sectors']:3d}  {f['name']}")
                continue
        info = inspect_ne(p)
        if info:
            kind = "DLL" if info["is_dll"] else "EXE"
            print(f"[Win16 NE {kind}] {p} ({info['size']:,} B) mod={info['module_name']!r} desc={info['description']!r} "
                  f"segs={len(info['segments'])} exp={len(info['exports'])} imp={info['imports']}")
            continue
        info = inspect_pe(p)
        if info:
            kind = "DLL" if info["is_dll"] else "EXE"
            fv = info["version_info"].get("FileVersion", "")
            fd = info["version_info"].get("FileDescription", "")
            print(f"[Win32 PE {kind}] {p} ({info['size']:,} B) link={info['linker']} exp={len(info['exports'])} "
                  f"rtti={info['rtti_count']} ver={fv!r} desc={fd!r}")
            if info["pdbs"]:
                print(f"    PDBs: {info['pdbs']}")


if __name__ == "__main__":
    sys.exit(main())
