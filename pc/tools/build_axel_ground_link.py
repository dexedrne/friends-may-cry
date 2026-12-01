"""Fit KH2 Axel's Disorder link to Lea's field rig and existing combo window."""
import argparse
import struct
from pathlib import Path

import numpy as np

from build_axel_guest import directory, get
from retarget_axel_guest import encode_track, read_track, rest_pose


def motion_at(pack, lane):
    bank, = struct.unpack_from('<I', pack, 32 + 4 * lane)
    clip = get(pack[bank:], 608)
    kind, _, tag, pos, size = directory(pack[bank:])[608]
    entry = next(row for row in directory(clip) if row[0] == 9)
    assert kind == 17
    return tag.rstrip(b'\0'), bank + pos + entry[3], entry[4]


def build(pack, donor, original, target):
    output = bytearray(pack)
    for lane in range(5):
        joints = 229 if lane < 2 else 12
        old_tag, offset, size = motion_at(pack, lane)
        tag, start, length = motion_at(donor, lane)
        if (old_tag, tag) != (b'1302', b'54B'):
            raise ValueError('Expected Lea throw and Axel Disorder link')
        raw = pack[offset:offset + size]
        frames = len(read_track(raw, joints))
        source = read_track(donor[start:start + length], joints)
        pose = source[np.linspace(0, len(source)-1, frames).round().astype(int)].astype(float)
        if lane < 2:
            name = ('P_EX100.mdlx', 'P_EX100_KH1F.mdlx')[lane]
            parents, before = rest_pose((original / name).read_bytes(), joints)
            new_parents, after = rest_pose((target / name).read_bytes(), joints)
            if parents != new_parents:
                raise ValueError('Axel joint hierarchy differs')
            for j, parent in enumerate(parents):
                pose[:,j,:3,:3] = pose[:,j,:3,:3] @ np.linalg.solve(before[j,:3,:3], after[j,:3,:3])
                if parent < 0:
                    pose[:,j,:3,3] += after[j,:3,3] - before[j,:3,3]
                else:
                    bind = np.linalg.solve(after[parent], after[j])
                    pose[:,j,:3,3] = (pose[:,parent] @ bind)[:,:3,3]
        encoded = encode_track(raw, pose)
        if len(encoded) != size:
            raise ValueError('Combo link timing changed')
        output[offset:offset + size] = encoded
    return output


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ('pack', 'donor', 'original_rig', 'target_rig', 'output'):
        parser.add_argument(arg, type=Path)
    a = parser.parse_args()
    a.output.write_bytes(build(a.pack.read_bytes(), a.donor.read_bytes(), a.original_rig, a.target_rig))
