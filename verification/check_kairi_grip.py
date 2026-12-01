"""Check the right-hand grip through Kairi's grounded and aerial attack clips."""
import argparse
from pathlib import Path
import struct
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "pc/tools"))
from retarget_axel_guest import entries, read_track, rest_pose


def track(pack, bank, slot, joints):
    offset, size = struct.unpack_from("<II", pack, bank + 24 + 16 * slot)
    clip = pack[bank + offset:bank + offset + size]
    motion = next(data for kind, data in entries(clip) if kind == 9)
    return read_track(motion, joints)


def check(look):
    parents, rest = rest_pose((look / "obj/P_EX100.mdlx").read_bytes(), 229)
    joints = np.arange(179, 201)
    parent = np.array(parents)[joints]
    relaxed = np.linalg.solve(rest[parent], rest[joints])
    pack = (look / "combo.bin").read_bytes()
    body, blade = struct.unpack_from("<II", pack, 4)
    reference = None
    for slot in (604, 608, 612, 616, 620, 724, 728, 732, 736):
        poses = track(pack, body, slot, 229).astype(float)
        weapon = track(pack, blade, slot, 12)
        if len(weapon) != len(poses) or not np.isfinite(weapon).all():
            raise ValueError(f"slot {slot} has an invalid or mismatched weapon track")
        local = np.linalg.solve(poses[:, parent], poses[:, joints])
        if reference is None:
            reference = local[0]
            if np.count_nonzero(np.abs(reference - relaxed).max(axis=(1, 2)) > .01) < 5:
                raise ValueError("attack starts with the relaxed hand")
        drift = np.abs(local - reference).max()
        if not np.isfinite(drift) or drift > .001:
            raise ValueError(f"slot {slot} loses grip, maximum matrix difference {drift}")
        print(f"slot {slot}: {len(poses)} poses, maximum grip matrix difference {drift:.6f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("look", type=Path, help="Kairi look directory containing obj/ and combo.bin")
    check(parser.parse_args().look)
