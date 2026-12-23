"""Bot: Takes a mod DLL's imports from the game off the list Windows binds, as no DLL has them: they are inside the game's
executable, where the game's mod loader finds them.

Windows reads a DLL's import descriptors up to the first empty one. This puts the game's after it, still inside the
import directory's size, which is how the loader finds them. Nothing in the file moves but those 20-byte descriptors."""
import argparse
import struct

IMPORT_DIRECTORY = 1
DESCRIPTOR = struct.Struct("<5I")
EMPTY = bytes(DESCRIPTOR.size)


class Image:
    """Bot: The parts of a 64-bit DLL file this needs."""

    def __init__(self, data):
        self.data = data
        headers = self.u32(0x3C)
        section_count, = struct.unpack_from("<H", data, headers + 6)
        optional_size, = struct.unpack_from("<H", data, headers + 20)
        optional = headers + 24
        if struct.unpack_from("<H", data, optional)[0] != 0x20B:
            raise SystemExit("not a 64-bit DLL")
        self.checksum_offset = optional + 64
        self.directories = optional + 112
        self.sections = [struct.unpack_from("<4I", data, optional + optional_size + 40 * index + 8) for index in range(section_count)]

    def u32(self, offset):
        return struct.unpack_from("<I", self.data, offset)[0]

    def offset(self, rva):
        for virtual_size, address, raw_size, raw_offset in self.sections:
            if address <= rva < address + min(virtual_size, raw_size):
                return raw_offset + rva - address
        raise SystemExit(f"address {rva:x} is in no section")

    def text(self, rva):
        start = self.offset(rva)
        return self.data[start:self.data.index(0, start)].decode()

    def write_checksum(self):
        struct.pack_into("<I", self.data, self.checksum_offset, 0)
        padded = bytes(self.data) + bytes(-len(self.data) % 4)
        total = sum(struct.unpack(f"<{len(padded) // 2}H", padded))
        while total >> 16:
            total = (total & 0xFFFF) + (total >> 16)
        struct.pack_into("<I", self.data, self.checksum_offset, total + len(self.data))


def hide(data, game_dlls):
    """Bot: Reorders the descriptors in place; returns the DLL names hidden and those left to Windows."""
    image = Image(data)
    directory = image.directories + 8 * IMPORT_DIRECTORY
    start, size = image.offset(image.u32(directory)), image.u32(directory + 4)
    descriptors = [bytes(data[start + at:start + at + DESCRIPTOR.size]) for at in range(0, size, DESCRIPTOR.size)]
    if size % DESCRIPTOR.size or descriptors.index(EMPTY) != len(descriptors) - 1:
        raise SystemExit("its import directory isn't one list ending in an empty descriptor; is it already hidden?")

    game, windows = [], []
    for descriptor in descriptors[:-1]:
        name = image.text(DESCRIPTOR.unpack(descriptor)[3])
        (game if name.lower() in game_dlls else windows).append((name, descriptor))
    if not game:
        raise SystemExit(f"it links to nothing in the game, which no mod module can: {', '.join(name for name, _ in windows)}")
    data[start:start + size] = b"".join([descriptor for _, descriptor in windows] + [EMPTY] + [descriptor for _, descriptor in game])
    image.write_checksum()
    return [name for name, _ in game], [name for name, _ in windows]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-dlls", required=True, help="the SDK's GameDlls.txt")
    parser.add_argument("dlls", nargs="+", help="the mod DLLs, edited in place")
    args = parser.parse_args()

    with open(args.game_dlls, encoding="utf-8") as file:
        game_dlls = {line.strip().lower() for line in file}
    for path in args.dlls:
        with open(path, "rb") as file:
            data = bytearray(file.read())
        hidden, left = hide(data, game_dlls)
        with open(path, "wb") as file:
            file.write(data)
        print(f"{path}: hid {', '.join(hidden)}; Windows binds {', '.join(left)}")


if __name__ == "__main__":
    main()
