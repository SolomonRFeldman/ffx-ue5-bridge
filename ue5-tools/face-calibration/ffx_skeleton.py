"""Reads a Dump FFX model (FXSK v5 or v10: bones, skinned meshes; v10 ends with cloth, unread here) and motion clip (FXMC), and poses the skeleton the way
FFXBridge's FFFXMotionClipSampler does: row-vector S * Rx * Ry * Rz locals, joints past the clip's bones at rest."""
import math
import struct

import numpy as np

FXSK_MAGIC, FXSK_VERSIONS = 0x4B535846, (5, 10)


class _Reader:
    def __init__(self, data):
        self.data, self.cursor = data, 0

    def skip(self, count):
        self.cursor += count

    def read(self, fmt):
        values = struct.unpack_from('<' + fmt, self.data, self.cursor)
        self.cursor += struct.calcsize('<' + fmt)
        return values if len(values) > 1 else values[0]

    def string(self):
        length = self.read('H')
        text = self.data[self.cursor:self.cursor + length].decode('utf-8')
        self.cursor += length
        return text


class Skeleton:
    """A model's bones (parent, rest fields), its bind pose and its skin: every vertex's bind position, joints and
    normalised weights."""

    def __init__(self, path):
        bones, parts, self.factor, meshes = _read_fxsk(path)
        self.bones = bones
        self.bind, segments = _assemble(bones, parts, meshes)
        self.inverse_bind = [np.linalg.inv(m) for m in self.bind]
        self.positions = np.concatenate([s['positions'] for s in segments])
        self.joints = np.concatenate([s['joints'] for s in segments])
        weights = np.concatenate([s['weights'] for s in segments])
        self.weights = weights / np.maximum(weights.sum(1, keepdims=True), 1e-9)
        self.children = {}
        for bone, (parent, _) in enumerate(bones):
            self.children.setdefault(parent, []).append(bone)

    def parent(self, bone):
        return self.bones[bone][0]

    def rest(self, bone):
        return self.bones[bone][1]

    def kids(self, bone):
        return self.children.get(bone, [])

    def subtree(self, bone):
        found, stack = [], [bone]
        while stack:
            b = stack.pop()
            found.append(b)
            stack += self.kids(b)
        return found

    def skinned_joints(self):
        return set(np.unique(self.joints[self.weights > 0]).tolist())

    def rest_locals(self):
        return [_compose(*_rest_trs(rest, True)) for _, rest in self.bones]

    def clip_locals(self, clip, frame):
        locals_ = []
        for bone, (_, rest) in enumerate(self.bones):
            if bone < clip.shape[1]:
                c = clip[frame, bone]
                radians = [math.remainder(v * 2 * math.pi, 2 * math.pi) for v in c[:3]]
                locals_.append(_compose(radians, list(c[3:6] * 4096.0 * self.factor), list(c[6:9])))
            else:
                locals_.append(_compose(*_rest_trs(rest, False)))
        return locals_

    def world(self, locals_):
        world = []
        for bone, (parent, _) in enumerate(self.bones):
            world.append(locals_[bone] @ world[parent] if parent >= 0 else locals_[bone])
        return world

    def skin(self, locals_):
        world = self.world(locals_)
        matrices = np.stack([self.inverse_bind[b] @ world[b] for b in range(len(self.bones))])
        homogeneous = np.c_[self.positions, np.ones(len(self.positions))]
        skinned = np.zeros_like(self.positions)
        for k in range(4):
            skinned += self.weights[:, k:k + 1] * np.einsum('ni,nij->nj', homogeneous, matrices[self.joints[:, k]])[:, :3]
        return skinned, world


def decode_clip(path):
    """Frames x bones x 9 (rotation in turns, translation, scale)."""
    record = open(path, 'rb').read()[24:]
    frames, bone_count = struct.unpack_from('<hh', record, 0)
    bits_offset, cursor = struct.unpack_from('<II', record, 8)
    values = np.zeros((frames, bone_count * 9))
    for channel in range(bone_count * 9):
        kind = (struct.unpack_from('<Q', record, bits_offset + channel // 32 * 8)[0] >> (channel % 32 * 2)) & 3
        if kind == 1:
            values[:, channel] = 1.0
        elif kind == 2:
            values[:, channel] = struct.unpack_from('<h', record, cursor)[0] / 4096.0
            cursor += 2
        elif kind == 3:
            size = struct.unpack_from('<h', record, cursor)[0]
            at, run, delta, value = cursor + 2, 0, 0, 0
            for f in range(frames):
                if run == 0:
                    lead = record[at]
                    at += 1
                    if lead & 0xC0 == 0x80:
                        run = lead & 0x3F
                    elif lead & 0x80:
                        raw = (record[at] << 6) | (lead & 0x3F)
                        at += 1
                        delta = raw - (1 << 14) if raw & (1 << 13) else raw
                    else:
                        delta = lead - 128 if lead & 0x40 else lead
                else:
                    run -= 1
                value = (value + delta + 32768) % 65536 - 32768
                values[f, channel] = value / 4096.0
            cursor += size // 2 * 2
    return values.reshape(frames, bone_count, 9)


def rotation_rows(rx, ry, rz):
    cx, sx, cy, sy, cz, sz = math.cos(rx), math.sin(rx), math.cos(ry), math.sin(ry), math.cos(rz), math.sin(rz)
    x = np.array([[1, 0, 0], [0, cx, sx], [0, -sx, cx]])
    y = np.array([[cy, 0, -sy], [0, 1, 0], [sy, 0, cy]])
    z = np.array([[cz, sz, 0], [-sz, cz, 0], [0, 0, 1]])
    return x @ y @ z


def _compose(radians, translation, scale):
    m = np.eye(4)
    m[:3, :3] = np.diag(scale) @ rotation_rows(*radians)
    m[3, :3] = translation
    return m


def _rest_trs(rest, bindable):
    radians = [math.radians(v / 100.0) for v in rest[:3]]
    scale = []
    for v in rest[6:9]:
        whole = int(v / 4096)
        scale.append(1 if whole == 0 and bindable else whole)
    return radians, [v / 1000.0 for v in rest[3:6]], scale


def _read_fxsk(path):
    r = _Reader(open(path, 'rb').read())
    magic, version = r.read('II')
    assert magic == FXSK_MAGIC and version in FXSK_VERSIONS, path
    r.string()
    r.read('H')
    bones = []
    for _ in range(r.read('i')):
        parent, *rest = r.read('h9h')
        bones.append((parent, rest))
    parts = [r.read('HB') for _ in range(r.read('i'))]
    for _ in range(r.read('i')):
        r.read('H')
        r.skip(2 * r.read('H'))
    factor = r.read('f')
    for _ in range(r.read('i')):
        r.read('BH3f')
    meshes = []
    for _ in range(r.read('i')):
        r.string()
        joints = []
        for _ in range(r.read('i')):
            name = r.string()
            parent = r.read('i')
            matrix = np.array(r.read('16f'), dtype=np.float64).reshape(4, 4)
            joints.append((name, parent, matrix))
        r.skip(r.read('i') * 64)
        segments, modes = [], []
        for _ in range(r.read('i')):
            r.skip(8)
            modes.append(r.read('i'))
            slots = []
            for _ in range(r.read('i')):
                slots.append(r.read('H'))
                r.read('H')
            vertex_count, index_count = r.read('ii')
            r.skip(index_count * 2)
            blocks = []
            for _ in range(r.read('i')):
                stride = r.read('I')
                r.read('I')
                for _ in range(r.read('i')):
                    r.skip(9)
                length = r.read('i')
                blocks.append(r.cursor)
                r.skip(length)
            segments.append(_decode_segment(r.data, slots, vertex_count, blocks))
        meshes.append((joints, modes, segments))
    return bones, parts, factor, meshes


def _decode_segment(data, slots, count, blocks):
    read = lambda block, dtype, width: np.frombuffer(data, dtype=dtype, count=count * width, offset=blocks[block]).reshape(count, width).astype(np.float64)
    segment = {'positions': read(0, '<f4', 3)}
    if slots:
        last = len(blocks) - 1
        segment['weights'] = read(last - 1, '<f4', 4)
        slot_bytes = np.frombuffer(data, dtype=np.uint8, count=count * 4, offset=blocks[last]).reshape(count, 4)
        segment['joints'] = np.array(slots)[slot_bytes]
    return segment


def _bone_index(name):
    assert name.startswith('SkeletonNode_'), name
    return int(name[len('SkeletonNode_'):])


def _assemble(bones, parts, meshes):
    """Bind pose per bone (a mesh's joint bind where it has one, else its rest under its parent) and every segment in
    model space, rigid parts skinned wholly to the bone they hang from."""
    bind_world = [None] * len(bones)
    segments, rigid = [], []
    all_skinned = all(skinned for _, skinned in parts)
    for index, (joints, modes, mesh_segments) in enumerate(meshes):
        if not joints:
            part = None if all_skinned else next((p for p in range(len(parts)) if p in modes), index if index < len(parts) else None)
            rigid.append((parts[part][0], mesh_segments))
            continue
        world, slice_bone = [], []
        for name, parent, local in joints:
            world.append(local @ world[parent] if parent >= 0 else local)
            bone = _bone_index(name)
            bind_world[bone] = world[-1]
            slice_bone.append(bone)
        for segment in mesh_segments:
            segment['joints'] = np.array(slice_bone)[segment['joints']]
            segments.append(segment)
    world = []
    for bone, (parent, rest) in enumerate(bones):
        local = _compose(*_rest_trs(rest, True))
        world.append(bind_world[bone] if bind_world[bone] is not None else (local @ world[parent] if parent >= 0 else local))
    for bone, mesh_segments in rigid:
        for segment in mesh_segments:
            p = np.c_[segment['positions'], np.ones(len(segment['positions']))] @ world[bone]
            segment['positions'] = p[:, :3]
            segment['joints'] = np.full((len(p), 4), bone)
            segment['weights'] = np.tile([1.0, 0, 0, 0], (len(p), 1))
            segments.append(segment)
    return world, segments
