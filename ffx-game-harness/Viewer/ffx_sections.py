# Bot: Reads what the mod publishes for the harness: the snapshot, and the room's walkmesh and exits sections.
# Mirrors fahrenheit/mods/ffx-ue5/src/GameHarness/GameHarnessLayout.cs; a version mismatch is shown, never guessed past.
import ctypes
import ctypes.wintypes as wt
import math
import re
import struct

SNAPSHOT_MMF = "FFX_UE5_GameHarness"
SNAPSHOT_LAYOUT = 8
WALKMESH_ANCHOR, WALKMESH_LAYOUT = "FFX_UE5_GameHarnessWalkmesh", 1
EXITS_ANCHOR, EXITS_LAYOUT = "FFX_UE5_GameHarnessExits", 1
TEXT_ANCHOR, TEXT_LAYOUT = "FFX_UE5_GameHarnessText", 2
LAYOUTS = {SNAPSHOT_MMF: SNAPSHOT_LAYOUT, WALKMESH_ANCHOR: WALKMESH_LAYOUT, EXITS_ANCHOR: EXITS_LAYOUT, TEXT_ANCHOR: TEXT_LAYOUT}
LAYOUT_SOURCE_VERSION = re.compile(r'(?:MmfName|AnchorName)\s*=\s*"([^"]+)";.*?LayoutVersion\s*=\s*(\d+);', re.S)
NO_CHOICE = 0xFF

ENCOUNTERS = {0: "none", 1: "normal", 2: "tenfold"}
STEER = {0: "Idle", 1: "Steering", 2: "Arrived", 3: "TimedOut", 4: "NoPlayer", 5: "NoCamera"}

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
kernel32.OpenFileMappingW.restype = wt.HANDLE
kernel32.OpenFileMappingW.argtypes = [wt.DWORD, wt.BOOL, wt.LPCWSTR]
kernel32.MapViewOfFile.restype = ctypes.c_void_p
kernel32.MapViewOfFile.argtypes = [wt.HANDLE, wt.DWORD, wt.DWORD, wt.DWORD, ctypes.c_size_t]
kernel32.UnmapViewOfFile.argtypes = [ctypes.c_void_p]
kernel32.CloseHandle.argtypes = [wt.HANDLE]
FILE_MAP_READ = 4


class MemoryBasicInformation(ctypes.Structure):
    _fields_ = [("BaseAddress", ctypes.c_void_p), ("AllocationBase", ctypes.c_void_p),
                ("AllocationProtect", wt.DWORD), ("PartitionId", wt.WORD), ("RegionSize", ctypes.c_size_t),
                ("State", wt.DWORD), ("Protect", wt.DWORD), ("Type", wt.DWORD)]


kernel32.VirtualQuery.argtypes = [ctypes.c_void_p, ctypes.POINTER(MemoryBasicInformation), ctypes.c_size_t]


# Bot: The sections whose layout version in the mod's GameHarnessLayout.cs differs from the one this file reads.
def layout_mismatches(layout_source):
    with open(layout_source, encoding="utf-8") as source:
        published = {name: int(version) for name, version in LAYOUT_SOURCE_VERSION.findall(source.read())}
    return [f"{name}: the mod publishes layout {published.get(name)}, the viewer reads {version}"
            for name, version in LAYOUTS.items() if published.get(name) != version]


def read_mapping(name):
    handle = kernel32.OpenFileMappingW(FILE_MAP_READ, False, name)
    if not handle:
        return None
    try:
        address = kernel32.MapViewOfFile(handle, FILE_MAP_READ, 0, 0, 0)
        if not address:
            return None
        try:
            info = MemoryBasicInformation()
            kernel32.VirtualQuery(address, ctypes.byref(info), ctypes.sizeof(info))
            return ctypes.string_at(address, info.RegionSize)
        finally:
            kernel32.UnmapViewOfFile(address)
    finally:
        kernel32.CloseHandle(handle)


# Bot: (generation key, bytes) of a generational section, or (None, reason). read_snapshot has checked its layout.
def read_section(anchor_name):
    anchor = read_mapping(anchor_name)
    if anchor is None:
        return None, "not published"
    session, generation = struct.unpack_from("<II", anchor, 4)
    if generation == 0:
        return None, "not published yet"
    data = read_mapping(f"{anchor_name}_{session}_{generation}")
    return (f"{session}_{generation}", data) if data is not None else (None, "section vanished")


# Bot: The running mod's walkmesh, exits or text section layout that differs from the one this file reads, which the
# startup check can't catch when the lease's worktree deployed a newer mod. An anchor reads 0 until its section opens.
def generational_mismatch():
    for anchor_name in (WALKMESH_ANCHOR, EXITS_ANCHOR, TEXT_ANCHOR):
        anchor = read_mapping(anchor_name)
        layout = struct.unpack_from("<I", anchor, 0)[0] if anchor else 0
        if layout not in (0, LAYOUTS[anchor_name]):
            return f"{anchor_name} is layout v{layout}, viewer expects v{LAYOUTS[anchor_name]}"
    return None


# Bot: The level name and choice labels of the text section generation a snapshot names, or None once replaced.
def read_text(session, generation):
    if generation == 0:
        return "", []
    data = read_mapping(f"{TEXT_ANCHOR}_{session}_{generation}")
    if data is None:
        return None
    at = 0

    def string():
        nonlocal at
        length = struct.unpack_from("<I", data, at)[0]
        text = bytes(data[at + 4:at + 4 + length]).decode("utf-8", "replace")
        at += 4 + length
        return text

    level = string()
    count = struct.unpack_from("<I", data, at)[0]
    at += 4
    return level, [string() for _ in range(count)]


# Bot: The mod's snapshot, {"error": ...} on a layout mismatch, or None when the game harness is off. The daemon opens
# the section too, zero-filled, before any FFX writes its layout, so layout 0 is "not published" rather than a mismatch.
def read_snapshot():
    snapshot = None
    for _ in range(20):
        raw = read_mapping(SNAPSHOT_MMF)
        if raw is None:
            return None
        layout = struct.unpack_from("<I", raw, 0)[0]
        if layout == 0:
            return None
        if layout != SNAPSHOT_LAYOUT:
            return {"error": f"{SNAPSHOT_MMF} is layout v{layout}, viewer expects v{SNAPSHOT_LAYOUT}"}
        mismatch = generational_mismatch()
        if mismatch:
            return {"error": mismatch}
        version_before = struct.unpack_from("<I", raw, 16)[0]
        # Bot: The mod's seqlock: an odd version means it is mid-write.
        if version_before & 1:
            continue
        u16 = lambda at: struct.unpack_from("<H", raw, at)[0]
        f32 = lambda at: struct.unpack_from("<f", raw, at)[0]
        text = read_text(struct.unpack_from("<I", raw, 40)[0], struct.unpack_from("<I", raw, 44)[0])
        if text is None:
            continue
        snapshot = {
            "tick": struct.unpack_from("<I", raw, 4)[0],
            "level": text[0],
            "room": u16(20),
            "story": u16(24),
            "in_battle": raw[26] != 0,
            "event": struct.unpack_from("<i", raw, 28)[0],
            "steer": STEER.get(raw[51], raw[51]),
            "encounters": ENCOUNTERS.get(raw[52], raw[52]),
            "player": None,
        }
        if raw[49]:
            yaw = f32(72)
            snapshot["player"] = {"x": f32(56), "y": f32(60), "z": f32(64), "facing": f32(68),
                                  "stick_yaw": None if math.isnan(yaw) else yaw,
                                  "triangle": struct.unpack_from("<h", raw, 54)[0]}
        if raw[27] != NO_CHOICE:
            snapshot["menu"] = {"window": raw[27], "cursor": raw[48], "options": text[1]}
        # Bot: The copy isn't atomic: keep it only if the mod didn't republish while it was taken.
        again = read_mapping(SNAPSHOT_MMF)
        if again is None or struct.unpack_from("<I", again, 16)[0] == version_before:
            return snapshot
    return snapshot


def decode_walkmesh(data):
    triangle_count, vertex_count = struct.unpack_from("<II", data, 0)
    scale = struct.unpack_from("<f", data, 8)[0]
    remap = struct.unpack_from("<16I", data, 16)
    triangles = []
    at = 80
    for _ in range(triangle_count):
        a, b, c, n0, n1, n2, flags = struct.unpack_from("<6hI", data, at)
        triangles.append([a, b, c, n0, n1, n2, flags & 0x7F])
        at += 16
    vertices = []
    for _ in range(vertex_count):
        x, y, z = struct.unpack_from("<3h", data, at)
        vertices.append([round(x / scale, 1), round(z / scale, 1)])
        at += 8

    def walkable(group):
        for _ in range(17):
            if group in (2, 14, 15):
                return False
            if 0x31 <= group < 0x40:
                group = remap[group - 0x31]
                continue
            return True
        return False

    return {"vertices": vertices,
            "triangles": [[t[0], t[1], t[2], t[3], t[4], t[5], walkable(t[6])] for t in triangles]}


def decode_exits(data):
    count = struct.unpack_from("<I", data, 0)[0]
    exits, at = [], 4
    for index in range(count):
        worker, armed, destination_count = struct.unpack_from("<HBB", data, at)
        sx, sy, sz, ex, ey, ez = struct.unpack_from("<6f", data, at + 4)
        at += 28
        leads_to = []
        for _ in range(destination_count):
            leads_to.append(list(struct.unpack_from("<hh", data, at)))
            at += 4
        exits.append({"index": index, "worker": worker, "armed": bool(armed), "leads_to": leads_to,
                      "start": [round(sx, 1), round(sz, 1)], "end": [round(ex, 1), round(ez, 1)]})
    return exits


# Bot: The room as the map pane draws it. In battle the sections hold a stub walkmesh and the field room's exits, so
# it shows none.
def read_room(snapshot, known_mesh_key):
    if snapshot is None or "error" in snapshot:
        return {"mesh_key": None, "mesh_status": "FFX isn't publishing", "exits": []}
    if snapshot["in_battle"]:
        return {"mesh_key": None, "mesh_status": "in battle", "exits": []}
    mesh_key, mesh_data = read_section(WALKMESH_ANCHOR)
    room = {"mesh_key": mesh_key}
    if mesh_key is None:
        room["mesh_status"] = mesh_data
    elif struct.unpack_from("<I", mesh_data, 0)[0] == 0:
        room["mesh_key"], room["mesh_status"] = None, "FFX has none loaded (title, event room)"
    elif mesh_key != known_mesh_key:
        room["mesh"] = decode_walkmesh(mesh_data)
    exits_key, exits_data = read_section(EXITS_ANCHOR)
    room["exits"] = decode_exits(exits_data) if exits_key else []
    return room
