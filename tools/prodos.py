"""Reads Apple II disk images (140 KB, DOS sector order) that hold a ProDOS volume."""
import struct

ORDER = [0, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 15]  # DOS sectors that make up the blocks of a track
SIZE = 143360


def read_volume(disk: bytes):
    """Returns the volume name and a list of (path, file type, contents), or None for any other kind of disk."""
    if len(disk) != SIZE:
        return None

    def block(number: int) -> bytes:
        track, half = number // 8, number % 8
        return b"".join(disk[(track * 16 + ORDER[half * 2 + i]) * 256:][:256] for i in (0, 1)).ljust(512, b"\0")

    def pointers(index: int) -> list:
        data = block(index)
        return [data[i] | data[256 + i] << 8 for i in range(256)]

    def contents(kind: int, key: int, size: int) -> bytes:
        blocks = [key] if kind == 1 else pointers(key) if kind == 2 else [p for m in pointers(key) for p in
                                                                          (pointers(m) if m else [0] * 256)]
        return b"".join(block(b) if b else bytes(512) for b in blocks[:(size + 511) // 512])[:size]

    files = []

    def directory(number: int, prefix: str, depth: int) -> None:
        first = True
        for _ in range(100):  # A damaged chain must end somewhere.
            data = block(number)
            for i in range(13):
                entry = data[4 + i * 39:][:39]
                kind, name = entry[0] >> 4, entry[1:1 + (entry[0] & 15)].decode("ascii", "replace")
                if first and i == 0 or kind == 0:
                    continue
                key, size = struct.unpack_from("<H", entry, 0x11)[0], int.from_bytes(entry[0x15:0x18], "little")
                if kind == 13 and depth < 10:
                    directory(key, prefix + name + "/", depth + 1)
                elif kind in (1, 2, 3):
                    files.append((prefix + name, entry[0x10], contents(kind, key, size)))
            first = False
            number = struct.unpack_from("<H", data, 2)[0]
            if not number:
                return

    head = block(2)[4:]
    if head[0] >> 4 != 15:  # The header of a volume
        return None
    directory(2, "", 0)
    return head[1:1 + (head[0] & 15)].decode("ascii", "replace"), files
