"""Measures every party close-up's face from Dump FFX's extract and writes FFX Face's calibration,
FFXFaceMetaHumanRest.cpp.

calibrate.py [<Dump FFX extract folder>]   (default: the one in the game folder, fahrenheit/mods/ffx-ue5/extract)"""
import os
import subprocess
import sys

from ffx_face import Face
from measure import carriers, lid_shut_at, still_offsets

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
REST_SOURCE = os.path.join(REPO, 'ue5-plugins', 'FFXBridge', 'Source', 'FFXBridge', 'Private', 'CharacterAnimation', 'Face',
                           'FFXFaceMetaHumanRest.cpp')

MODELS = ['c101', 'c102', 'c103', 'c104', 'c105', 'c106', 'c107']

# Bot: What each sculpt holds at rest, matched by eye against FFX's still face.
EXPRESSION = {'c101': {'mouthCornerPullL': 0.25, 'mouthCornerPullR': 0.25, 'eyeCheekRaiseL': 0.15, 'eyeCheekRaiseR': 0.15},
              'c102': {},
              'c103': {'eyeBlinkR': 1.0, 'browDownL': 0.3, 'browDownR': 0.3},
              'c104': {'browDownL': 0.35, 'browDownR': 0.35},
              'c105': {'mouthCornerPullL': 0.4, 'mouthCornerPullR': 0.4},
              'c106': {},
              'c107': {'mouthCornerPullL': 0.3, 'mouthCornerPullR': 0.3}}

# Bot: Lulu's visible eye's margins meet at 27 degrees, but FFX shows it shut at 21.7 in her clips.
LID_SHUT_SEEN = {'c106': 21.5}

SOURCE_HEAD = '''// Bot: Written by ue5-tools/face-calibration/calibrate.py; regenerate it there rather than editing it here.
#include "CharacterAnimation/Face/FFXFaceRest.h"

#include "CharacterAnimation/Face/FFXMetaHumanFace.h"

const TArray<FFFXFaceRest>& MetaHumanFaceRest()
{
    using enum EFFXFaceRole;
    const auto Curve = [](const TCHAR* Name) { return FFFXMetaHumanFace::ExpressionCurve(Name); };
    static const TArray<FFFXFaceRest> Rest = {'''
SOURCE_TAIL = '''    };
    return Rest;
}
'''


def motion_prefix(model):
    """A party model's own motion banks carry its number in hex, as FFXMotionBankKey's owner prefix does: c101 m0065."""
    return f'm{int(model[1:]):04X}'


def calibrate(extract, model):
    face = Face(os.path.join(extract, 'skeletons', f'chr_pc_{model}.fxsk'))
    spots = carriers(face)
    offsets = still_offsets(face, spots, os.path.join(extract, 'motion'), motion_prefix(model))
    shut = LID_SHUT_SEEN.get(model)
    if shut is None:
        shut = lid_shut_at(face, 'L')
        if shut is None:
            shut = lid_shut_at(face, 'R')
    if shut is None:
        raise ValueError(f'{model}: neither upper lid meets its lower lid')
    return spots, offsets, shut


def number(v):
    text = f'{v:.3f}'.rstrip('0').rstrip('.')
    return '0' if text in ('-0', '') else text


def float_literal(v):
    text = number(v)
    return (text if '.' in text else text + '.0') + 'f'


def vector(v):
    return 'FVector(' + ', '.join(number(x) for x in v) + ')'


def rest_source(model, spots, offsets, shut):
    held = ', '.join(f'{{ Curve(TEXT("{curve}")), {float_literal(value)} }}'
                     for curve, value in EXPRESSION[model].items())
    lines = [f'        {{ TEXT("{model}"), {float_literal(shut)}, {{ {held} }}, {{']
    for spot, spot_carriers in spots.items():
        # Bot: The face root keeps whatever weight the joints leave.
        inner = ', '.join(f'{{ {c["joint"]}, {float_literal(c["weight"])}, {vector(c["anchor"])} }}' for c in spot_carriers if c['joint'] != 'Face')
        lines.append(f'            {{ {spot}, {{ {inner} }} }},')
    lines.append('        }, {')
    for spot, offset in offsets.items():
        lines.append(f'            {{ {spot + ",":11} {vector(offset)} }},')
    lines.append('        } },')
    return lines


def dumped_extract():
    found = subprocess.run(['pwsh', '-NoProfile', '-File', os.path.join(REPO, 'game-folder.ps1')], stdout=subprocess.PIPE, encoding='oem')
    if found.returncode != 0:
        raise SystemExit(found.returncode)
    return os.path.join(found.stdout.strip(), 'fahrenheit', 'mods', 'ffx-ue5', 'extract')


def main():
    extract = sys.argv[1] if len(sys.argv) > 1 else dumped_extract()
    lines = [SOURCE_HEAD]
    for model in MODELS:
        spots, offsets, shut = calibrate(extract, model)
        print(f'{model}: spots {", ".join(spots)}; lid shuts at {shut}')
        lines += rest_source(model, spots, offsets, shut)
    lines.append(SOURCE_TAIL)
    with open(REST_SOURCE, 'w', encoding='utf-8', newline='\n') as out:
        out.write('\n'.join(lines))
    print(f'wrote {len(MODELS)} models to {REST_SOURCE}')


if __name__ == '__main__':
    main()
