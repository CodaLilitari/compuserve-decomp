#!/usr/bin/env python3
"""List the packet fields that the original CompuServe programs write and read, function by function.

    python3 tools/hmi_calls.py CCT240C.DLL [name part ...]
    python3 tools/hmi_calls.py WINCIM.EXE [protocol ...]

CCT240C.DLL (WinCIM 2.5) and CCTC230.DLL (the Internet dialer of WinCIM 2.0.1) export the functions that build
and read packets under their own names. WINCIM.EXE does not use these libraries. It has its own functions, which
have no names; the ones of version 2.0.1 were identified by reading them and are listed below. A number selects
the functions of WINCIM.EXE that build or await a packet of that protocol (2 is mail).

This disassembles each function and prints its calls to them in order, with the constants pushed before each
call. Jumps are shown, because fields can be optional or repeat.
The files are read as data. Needs: pip install capstone
"""
import hashlib
import re
import struct
import sys

from capstone import CS_ARCH_X86, CS_MODE_16, Cs


WINCIM_201 = "4a264525027b7b8351d5f764f62b1ddec6b09c7cbaa1ebefd7cd8a6528e76ea2"
WINCIM_201_NAMES = {  # (segment, offset) -> our names. Arguments are pushed from right to left.
    (87, 0x07EF): "startProtocol", (93, 0x05AC): "begin", (93, 0x05E5): "putByte", (93, 0x0615): "putCode",
    (93, 0x0644): "putWord", (93, 0x0669): "putLong", (93, 0x0687): "putCount", (93, 0x06BC): "putCount24",
    (93, 0x06F5): "putString", (93, 0x0758): "putStringFrom", (93, 0x079B): "putTimestamp", (93, 0x07E7): "putDate",
    (93, 0x0814): "send", (93, 0x083E): "receive", (93, 0x08AE): "answerShutdown", (93, 0x093E): "await",
    (93, 0x0CF6): "getByte", (93, 0x0D1E): "getCode", (93, 0x0D55): "getWord", (93, 0x0D74): "getLong",
    (93, 0x0DA4): "getCount", (93, 0x0DCC): "getCount24", (93, 0x0E15): "getString", (93, 0x0EA7): "getDate",
    (93, 0x0EF2): "getTimestamp", (93, 0x0F5F): "getCodedDate", (93, 0x1024): "getPrompts",
    (93, 0x1105): "answerPrompts", (93, 0x11F9): "handlePrompts",
}
FUNCTION_START = bytes.fromhex("8cd090")  # mov ax, ss / nop: how the compiler of WINCIM.EXE begins a function


class Library:
    """The parts of a 16-bit Windows (NE) file that are needed to follow calls between segments."""

    def __init__(self, path):
        data = self.data = open(path, "rb").read()
        ne = struct.unpack_from("<I", data, 0x3C)[0]
        if data[ne:ne + 2] != b"NE":
            raise SystemExit(f"{path} is not a 16-bit Windows file.")
        word = lambda at: struct.unpack_from("<H", data, ne + at)[0]
        shift = word(0x32) or 9
        self.segments, self.far = [], {}
        for i in range(word(0x1C)):
            start, size, flags, _ = struct.unpack_from("<4H", data, ne + word(0x22) + i * 8)
            start, size = start << shift, size or 0x10000
            self.segments.append(data[start:start + size])
            if flags & 0x100:
                self.relocations(i + 1, start + size)
        self.entries(ne + word(0x04))
        self.names = {}  # (segment, offset) -> name
        imported = struct.unpack_from("<I", data, ne + 0x2C)[0]
        for table in (ne + word(0x26), imported):
            while data[table]:
                size = data[table]
                name = data[table + 1:table + 1 + size].decode("latin1")
                ordinal = struct.unpack_from("<H", data, table + 1 + size)[0]
                if ordinal in self.entry:
                    self.names[self.entry[ordinal]] = name
                table += size + 3

    def relocations(self, segment, at):
        count = struct.unpack_from("<H", self.data, at)[0]
        code = self.segments[segment - 1]
        for i in range(count):
            kind, flags, offset, a, b = struct.unpack_from("<BBHHH", self.data, at + 2 + i * 8)
            target = (a & 0xFF, b) if flags & 3 == 0 else None  # Only references inside this file matter
            for _ in range(4096):  # Places that share a target are chained through the code
                self.far[(segment, offset)] = (kind & 15, target)
                if flags & 4 or offset + 2 > len(code):
                    break
                following = struct.unpack_from("<H", code, offset)[0]
                if following == 0xFFFF:
                    break
                offset = following

    def entries(self, at):
        self.entry, ordinal = {}, 1
        while self.data[at]:
            count, segment = self.data[at], self.data[at + 1]
            at += 2
            for _ in range(count):
                if segment == 0xFF:
                    self.entry[ordinal] = (self.data[at + 3], struct.unpack_from("<H", self.data, at + 4)[0])
                    at += 6
                elif segment:
                    self.entry[ordinal] = (segment, struct.unpack_from("<H", self.data, at + 1)[0])
                    at += 3
                ordinal += 1

    def resolve(self, target):
        if target and target[0] == 0xFF:  # A movable segment is named by its entry number
            return self.entry.get(target[1])
        return target

    def name_wincim(self):
        """WINCIM.EXE 2.0.1 has no names inside. Returns all of its functions."""
        self.names = dict(WINCIM_201_NAMES)
        starts = {}
        for segment, code in enumerate(self.segments, 1):
            at = code.find(FUNCTION_START)
            while at >= 0:
                starts.setdefault(segment, []).append(at)
                at = code.find(FUNCTION_START, at + 1)
        self.starts = starts
        return [(segment, at) for segment in starts for at in starts[segment]]

    def calls(self, start):
        """Yield (offset, text) for the calls and jumps of one function."""
        segment, offset = start
        code = self.segments[segment - 1]
        starts = getattr(self, "starts", {}).get(segment) or [o for (s, o) in self.names if s == segment]
        limit = min((o for o in starts if o > offset), default=len(code))
        reader = Cs(CS_ARCH_X86, CS_MODE_16)
        pushed = []
        for ins in reader.disasm(code[offset:limit], offset):
            if ins.mnemonic == "push":
                pushed.append(ins.op_str)
            elif ins.mnemonic in ("call", "lcall"):
                target = None
                if ins.mnemonic == "lcall":
                    # Either the whole address is filled in when the library loads, or only its segment
                    target = self.resolve(self.far.get((segment, ins.address + 1), (0, None))[1])
                    if not target:
                        target = self.far.get((segment, ins.address + 3), (0, None))[1]
                        target = target and (target[0], struct.unpack_from("<H", code, ins.address + 1)[0])
                elif ins.op_str.startswith("0x"):
                    target = (segment, int(ins.op_str, 16))
                name = self.names.get(target) if target else None
                if name or target:
                    yield ins.address, f"{name or 'seg%d:%04X' % target}({', '.join(pushed)})"
                pushed = []
            elif ins.mnemonic[0] == "j" or ins.mnemonic == "loop":
                yield ins.address, f"{ins.mnemonic} {ins.op_str}"
                pushed = []
            elif ins.mnemonic in ("retf", "ret"):
                yield ins.address, ins.mnemonic
                pushed = []


def show_wincim(library, protocols):
    for start in library.name_wincim():
        if start in library.names and start[0] == 93:
            continue
        lines = list(library.calls(start))
        used = set()
        for _, text in lines:
            found = re.match(r"(begin|await)\((.*)\)", text)
            if found:  # The protocol is the first argument, so it is pushed last.
                last = found.group(2).split(", ")[-1]
                used.add(int(last, 0) if re.fullmatch(r"0x[0-9a-f]+|\d+", last) else last)
        if used and (not protocols or used & set(protocols)):
            print(f"seg{start[0]}:{start[1]:04X}")
            for offset, text in lines:
                print(f"  {offset:04X}  {text}")


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    library = Library(sys.argv[1])
    if hashlib.sha256(library.data).hexdigest() == WINCIM_201:
        show_wincim(library, [int(w, 0) for w in sys.argv[2:]])
        return
    wanted = [w.upper() for w in sys.argv[2:]]
    for start, name in sorted(library.names.items()):
        if wanted and not any(re.search(w, name) for w in wanted):
            continue
        print(f"{name}  seg{start[0]}:{start[1]:04X}")
        for offset, text in library.calls(start):
            print(f"  {offset:04X}  {text}")


if __name__ == "__main__":
    main()
