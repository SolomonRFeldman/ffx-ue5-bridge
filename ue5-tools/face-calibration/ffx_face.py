"""A close-up model's face rig: its face root and role joints found from their rest offsets by the same boxes as
FFXBridge's FFXFaceRig.cpp (change both together), and positions in the face root's axes in eye spacings (the eye
sockets' distance apart)."""
import math

import numpy as np

from ffx_skeleton import Skeleton, rotation_rows

ROLES = ['Jaw', 'LowerLip', 'CornerL', 'CornerR', 'BrowInnerL', 'BrowInnerR', 'BrowOuterL', 'BrowOuterR',
         'UpperLidL', 'UpperLidR', 'LowerLidL', 'LowerLidR', 'EyeL', 'EyeR']


class Face:
    def __init__(self, fxsk_path):
        self.skeleton = Skeleton(fxsk_path)
        self.root, self.role_joints = _label(self.skeleton)
        if self.joint('EyeL') < 0:
            raise ValueError(f'{fxsk_path} has no left eye to measure eye spacings by')
        face = self.skeleton.bind[self.root][:3, :3]
        self.face_bind = face / np.linalg.norm(face, axis=1, keepdims=True)
        self.origin_bind = self.skeleton.bind[self.root][3, :3]
        socket = self.skeleton.parent(self.joint('EyeL'))
        self.spacing = 2 * abs(((self.skeleton.bind[socket][3, :3] - self.origin_bind) @ self.face_bind.T)[0])

    def joint(self, role):
        return self.role_joints[ROLES.index(role)]

    def share(self, joint):
        """Each vertex's skin weight on the joint and everything under it."""
        sk = self.skeleton
        return (sk.weights * np.isin(sk.joints, sk.subtree(joint))).sum(1)

    def own_weight(self, joint):
        sk = self.skeleton
        return (sk.weights * (sk.joints == joint)).sum(1)

    def bind_in_face(self, point):
        return (point - self.origin_bind) @ self.face_bind.T / self.spacing

    def face_frame(self, world):
        rotation = world[self.root][:3, :3]
        return rotation / np.linalg.norm(rotation, axis=1, keepdims=True), world[self.root][3, :3]

    def skin_in_face(self, locals_):
        skinned, world = self.skeleton.skin(locals_)
        rotation, origin = self.face_frame(world)
        return (skinned - origin) @ rotation.T / self.spacing

    def rest_rotation(self, joint):
        return rotation_rows(*[math.radians(v / 100) for v in self.skeleton.rest(joint)[:3]])

    def rest_in_face(self, joint):
        """The joint's rest rotation chained up to the face root."""
        m = np.eye(3)
        while joint != self.root:
            m = m @ self.rest_rotation(joint)
            joint = self.skeleton.parent(joint)
        return m


def _label(sk):
    bones = sk.bones
    tr = lambda j: bones[j][1][3:6]
    rot = lambda j: bones[j][1][0:3]
    side = lambda j: 'L' if tr(j)[0] > 0 else 'R'

    def is_brow_inner(j):
        x, y, z = tr(j)
        return 150 <= abs(x) <= 260 and -260 <= y <= -60 and -300 <= z <= 20

    roots = [j for j in range(len(bones)) if len(sk.kids(j)) >= 16 and sum(is_brow_inner(k) for k in sk.kids(j)) == 2]
    if len(roots) != 1:
        raise ValueError(f'found {len(roots)} face roots, expected one')
    root = roots[0]
    found, sockets = {}, {}
    for socket in sk.kids(root):
        for eye in sk.kids(socket):
            if rot(eye) == [0, -9000, 0] and tr(eye) == [0, 0, 0] and tr(socket)[0] != 0:
                found['Eye' + side(socket)] = eye
                sockets[side(socket)] = socket
    for j in sk.kids(root):
        x, y, z = tr(j)
        if is_brow_inner(j):
            found['BrowInner' + side(j)] = j
        elif 400 <= abs(x) <= 620 and -200 <= y <= -90 and -20 <= z <= 60:
            found['BrowOuter' + side(j)] = j
        elif 250 <= abs(x) <= 440 and 25 <= y <= 60 and -880 <= z <= -680:
            found['LowerLid' + side(j)] = j
    skinned = sk.skinned_joints()
    for s, socket in sockets.items():
        lids = [j for j in sk.kids(root) if j != socket and (tr(j)[0] > 0) == (s == 'L') and j in skinned
                and 250 <= abs(tr(j)[0]) <= 440 and -20 <= tr(j)[1] < 25 and -760 <= tr(j)[2] <= -600]
        if lids:
            found['UpperLid' + s] = min(lids, key=lambda j: (abs(tr(j)[2] - tr(socket)[2]), -len(sk.kids(j))))
    midline = [j for j in sk.kids(root) if tr(j)[0] == 0 and tr(j)[1] > 100 and len(sk.kids(j)) >= 2]
    if midline:
        jaw = max(midline, key=lambda j: len(sk.kids(j)))
        found['Jaw'] = jaw
        lips = [k for k in sk.kids(jaw) if tr(k)[0] == 0 and tr(k)[1] >= 400 and tr(k)[2] <= -600]
        if lips:
            found['LowerLip'] = lips[0]
    for group in [root] + [j for j in sk.kids(root) if tr(j) == [0, 0, 0]]:
        for j in sk.kids(group):
            x, y, z = tr(j)
            if 80 <= abs(x) <= 200 and 520 <= y <= 700 and -770 <= z <= -690:
                found['Corner' + side(j)] = j
    return root, [found.get(role, -1) for role in ROLES]
