"""The three things FFX Face's Rest holds per model, measured from its Dump FFX skeleton and clips: each spot's carriers
(how the skin blends it over the face joints), the still offsets (the face its idle clips hold) and the upper lid
turn that shuts its eye."""
import math
import os

import numpy as np

from ffx_face import ROLES
from ffx_skeleton import decode_clip, rotation_rows

SPOTS = ['Jaw', 'LowerLip', 'CornerL', 'CornerR', 'LowerLidL', 'LowerLidR', 'BrowInnerL', 'BrowInnerR', 'BrowOuterL',
         'BrowOuterR']
MOUTH = ['Jaw', 'LowerLip', 'CornerL', 'CornerR']
FACE_ROOT = 'Face'
MIN_CARRIER_SHARE = 0.01
STILL_MOUTH = 0.004  # Bot: eye spacings the mouth may wander in a still clip, under a quarter millimetre on Rosa.
NEGLIGIBLE_OFFSET = 0.003


def carriers(face):
    """Per spot, over the skin its role joint owns (weighted by that share squared): each carrying joint's weight and
    where its share of that skin sits at bind, in face axes. Joints with no role pass their share up to the nearest
    role joint, or to the face root."""
    sk = face.skeleton
    role_of = {face.joint(r): r for r in ROLES if face.joint(r) >= 0}
    spots = {}
    for spot in SPOTS:
        joint = face.joint(spot)
        if joint < 0:
            continue
        focus = face.share(joint) ** 2
        weight = np.zeros(len(sk.bones))
        anchor = np.zeros((len(sk.bones), 3))
        for k in range(4):
            carried = focus * sk.weights[:, k]
            np.add.at(weight, sk.joints[:, k], carried)
            np.add.at(anchor, sk.joints[:, k], carried[:, None] * sk.positions)
        merged = {}
        for j in np.nonzero(weight > MIN_CARRIER_SHARE * focus.sum())[0]:
            carrier = j
            while carrier not in role_of and carrier != face.root and sk.parent(carrier) >= 0:
                carrier = sk.parent(carrier)
            if carrier not in role_of:
                carrier = face.root
            w, a = merged.get(carrier, (0.0, np.zeros(3)))
            merged[carrier] = (w + weight[j], a + anchor[j])
        total = sum(w for w, _ in merged.values())
        spots[spot] = [{'joint': role_of.get(j, FACE_ROOT), 'weight': round(w / total, 3),
                        'anchor': [round(v, 3) for v in face.bind_in_face(a / w)]}
                       for j, (w, a) in sorted(merged.items(), key=lambda item: -item[1][0])]
    return spots


def spot_positions(face, spots, locals_):
    """Every spot carried by its blend under the pose, in the posed face's axes; a spot with no joint reads zero."""
    world = face.skeleton.world(locals_)
    rotation, origin = face.face_frame(world)
    positions = []
    for spot in SPOTS:
        if spot not in spots:
            positions.append(np.zeros(3))
            continue
        p = np.zeros(3)
        for carrier in spots[spot]:
            j = face.root if carrier['joint'] == FACE_ROOT else face.joint(carrier['joint'])
            anchor = face.origin_bind + np.array(carrier['anchor']) @ face.face_bind * face.spacing
            p += carrier['weight'] * (np.r_[anchor, 1] @ face.skeleton.inverse_bind[j] @ world[j])[:3]
        positions.append((p - origin) @ rotation.T / face.spacing)
    return np.array(positions)


def still_offsets(face, spots, motion_folder, motion_prefix):
    """The median face the model's own (non-event) clips hold where the mouth never moves, against its rest, negated:
    added to every spot's move, FFX's moves read from the face its animators treat as neutral."""
    sk = face.skeleton
    rest = spot_positions(face, spots, sk.rest_locals())
    mouth = [SPOTS.index(s) for s in MOUTH]
    held = []
    for bank in sorted(os.listdir(motion_folder)):
        if not bank.startswith(motion_prefix + '_') or '_room' in bank:
            continue
        for name in sorted(os.listdir(os.path.join(motion_folder, bank))):
            clip = decode_clip(os.path.join(motion_folder, bank, name))
            if clip.shape[1] < len(sk.bones) - 1:
                continue
            frames = np.array([spot_positions(face, spots, sk.clip_locals(clip, f)) - rest for f in range(0, clip.shape[0], 2)])
            span = np.linalg.norm(frames[:, mouth].max(0) - frames[:, mouth].min(0), axis=1).max()
            if span < STILL_MOUTH:
                held.append(frames.mean(0))
    if not held:
        raise ValueError(f'no {motion_prefix} idle clip holds the mouth still')
    still = np.median(np.array(held), 0)
    offsets = {}
    for i, spot in enumerate(SPOTS):
        v = np.where(np.abs(still[i]) < NEGLIGIBLE_OFFSET, 0, -still[i]).round(3)
        if np.any(v):
            offsets[spot] = [float(x) + 0.0 for x in v]
    return offsets


def lid_shut_at(face, side):
    """The upper lid's turn (Rx about the face axes, degrees) at which its skinned margin first meets the lower lid's
    margin in the eye's column, from rest; None when that eye's lids carry no skin there."""
    sk = face.skeleton
    lid, lower, eye = face.joint('UpperLid' + side), face.joint('LowerLid' + side), face.joint('Eye' + side)
    if min(lid, lower, eye) < 0:
        return None
    rest_locals = sk.rest_locals()
    rest = face.skin_in_face(rest_locals)
    eye_centre = face.bind_in_face(sk.bind[eye][3, :3])
    column = np.abs(rest[:, 0] - eye_centre[0]) < 0.06
    in_front = rest[:, 2] < eye_centre[2]
    upper_margin = np.where(column & in_front & (face.own_weight(lid) > 0.3))[0]
    lower_margin = np.where(column & in_front & (face.own_weight(lower) > 0.3) & (rest[:, 1] > eye_centre[1] - 0.02))[0]
    if not len(upper_margin) or not len(lower_margin):
        return None
    rest_in_face = face.rest_in_face(lid)
    for angle in np.arange(-10, 45, 0.5):
        posed = list(rest_locals)
        posed[lid] = rest_locals[lid].copy()
        # Bot: inverts FFXFaceRig's turn from rest, R = RIF^T . Posed . Rest^T . RIF, for Posed.
        posed[lid][:3, :3] = rest_in_face @ rotation_rows(math.radians(angle), 0, 0) @ rest_in_face.T @ face.rest_rotation(lid)
        skin = face.skin_in_face(posed)
        if skin[lower_margin, 1].min() - skin[upper_margin, 1].max() <= 0:
            return float(angle)
    return None
