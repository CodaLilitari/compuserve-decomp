#!/usr/bin/env python3
"""Clean-room unpacker for InstallShield v2 (65 5D 13 8C) and v3 (13 5D 65 8C) archives via libdynamite."""
import ctypes
import os
import struct
import sys

LIB = ctypes.CDLL("libdynamite.so.0")
READER_CB = ctypes.CFUNCTYPE(ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p)
WRITER_CB = ctypes.CFUNCTYPE(ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p)
LIB.dynamite_explode.argtypes = [READER_CB, WRITER_CB, ctypes.c_void_p]
LIB.dynamite_explode.restype = ctypes.c_int


def explode_dcl(comp: bytes) -> bytes:
    pos = [0]
    out = bytearray()

    def reader(buf, size, _cookie):
        rem = len(comp) - pos[0]
        n = min(size, rem)
        if n > 0:
            ctypes.memmove(buf, comp[pos[0]:pos[0] + n], n)
            pos[0] += n
        return n

    def writer(buf, size, _cookie):
        if size > 0:
            out.extend(ctypes.string_at(buf, size))
        return size

    rc = LIB.dynamite_explode(READER_CB(reader), WRITER_CB(writer), None)
    if rc != 0:
        raise RuntimeError(f"dynamite_explode failed with code {rc}")
    return bytes(out)


def safe_name(name: str) -> str:
    """An archive decides about names inside the target folder, never about places outside of it."""
    parts = [p for p in name.replace("\\", "/").split("/") if p not in ("", ".", "..")]
    if not parts or any(":" in p or "\0" in p for p in parts):
        raise ValueError(f"The archive holds an impossible file name: {name!r}")
    return os.path.join(*parts)


def unpack_v3(data: bytes, out_dir: str) -> list:
    if len(data) < 0xFF or data[:4] != b"\x13\x5d\x65\x8c":
        return []
    file_count = struct.unpack_from("<H", data, 0x0C)[0]
    dir_list_off = struct.unpack_from("<I", data, 0x29)[0]
    dir_count = struct.unpack_from("<H", data, 0x31)[0]
    file_list_off = struct.unpack_from("<I", data, 0x33)[0]

    # Parse directory table
    dirs = []
    pos = dir_list_off
    for _ in range(dir_count):
        if pos + 6 > len(data):
            break
        _fc, rec_len, name_len = struct.unpack_from("<HHH", data, pos)
        dname = data[pos + 6:pos + 6 + name_len].decode("latin1", "replace").strip("\\/")
        dirs.append(dname)
        pos += rec_len if rec_len >= 6 else (6 + name_len)

    # Parse file table and sequentially unpack data starting at 0xFF
    extracted = []
    pos = file_list_off
    data_off = 0xFF
    for _ in range(file_count):
        if pos + 30 > len(data):
            break
        vol_end = data[pos]
        dir_idx = struct.unpack_from("<H", data, pos + 1)[0]
        uncomp_sz = struct.unpack_from("<I", data, pos + 3)[0]
        comp_sz = struct.unpack_from("<I", data, pos + 7)[0]
        chunk_off = struct.unpack_from("<I", data, pos + 11)[0]
        # pos+15: dos_date(2), dos_time(2), attr(4)
        rec_len = struct.unpack_from("<H", data, pos + 23)[0]
        # pos+25..28: reserved/flags
        name_len = data[pos + 29]
        fname = data[pos + 30:pos + 30 + name_len].decode("latin1", "replace").replace("\\", "/")
        pos += rec_len

        comp_slice = data[data_off:data_off + comp_sz]
        data_off += comp_sz

        if comp_sz == uncomp_sz and comp_sz > 0:
            try:
                raw = explode_dcl(comp_slice)
                if len(raw) != uncomp_sz:
                    raw = comp_slice
            except Exception:
                raw = comp_slice
        elif comp_sz == 0:
            raw = b""
        else:
            raw = explode_dcl(comp_slice)

        sub = dirs[dir_idx] if dir_idx < len(dirs) and dirs[dir_idx] else ""
        rel = os.path.join(sub, fname) if sub else fname
        dest = os.path.join(out_dir, safe_name(rel))
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, "wb") as wf:
            wf.write(raw)
        extracted.append((rel, len(raw)))
    return extracted


def unpack_v2(data: bytes, out_dir: str) -> list:
    """InstallShield v2 / Sterling Technologies (65 5D 13 8C 08 01 03 00)."""
    if len(data) < 0x1E or data[:4] != b"\x65\x5d\x13\x8c":
        return []
    extracted = []
    pos = 0x0D
    while pos + 17 < len(data):
        comp_sz, next_off = struct.unpack_from("<II", data, pos + 1)
        name_len = data[pos + 15]
        if name_len == 0 or pos + 16 + name_len + 1 + comp_sz > len(data):
            break
        fname = data[pos + 16:pos + 16 + name_len].decode("latin1", "replace").replace("\\", "/")
        ss = pos + 16 + name_len + 1  # skip 1-byte NUL terminator after filename
        comp_slice = data[ss:ss + comp_sz]
        try:
            raw = explode_dcl(comp_slice)
        except Exception:
            raw = comp_slice
        dest = os.path.join(out_dir, safe_name(fname))
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, "wb") as wf:
            wf.write(raw)
        extracted.append((fname, len(raw)))
        if next_off <= pos or next_off >= len(data):
            pos = ss + comp_sz
        else:
            pos = next_off
    return extracted


def unpack_file(path: str, out_dir: str) -> list:
    data = open(path, "rb").read()
    if data[:4] == b"\x13\x5d\x65\x8c":
        return unpack_v3(data, out_dir)
    if data[:4] == b"\x65\x5d\x13\x8c":
        return unpack_v2(data, out_dir)
    return []


def main():
    if len(sys.argv) < 3:
        print("Usage: unpack_ishield.py <out_dir> <archive1> [archive2 ...]")
        return 1
    out_dir = sys.argv[1]
    os.makedirs(out_dir, exist_ok=True)
    for p in sys.argv[2:]:
        try:
            res = unpack_file(p, out_dir)
            if res:
                print(f"[OK] {os.path.basename(p)}: {len(res)} files ({', '.join(n for n, _ in res[:6])}{'...' if len(res)>6 else ''})")
        except Exception as e:
            print(f"[ERR] {os.path.basename(p)}: {e}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
