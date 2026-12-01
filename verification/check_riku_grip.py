"""Check Riku's weapon pivot relative to the grip through the three ground swings."""
from pathlib import Path
import struct
import sys

import numpy as np

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "pc/tools"))
from normalize_axel_attacks import entries
from retarget_axel_guest import read_track


def check(mset):
    reference = None
    for slot in (1024, 1025, 1026):
        _, _, _, offset, size = struct.unpack_from('<HH4sII', mset, 16 + slot * 16)
        motion = next(data for kind, data in entries(mset[offset:offset + size]) if kind == 9)
        poses = read_track(motion, 227).astype(float)
        # Joint 199 anchors the grip. The blade mesh is bound to joint 226.
        pivot = np.linalg.solve(poses[:, 199], poses[:, 226])[:, :3, 3]
        if reference is None:
            reference = pivot[0]
        drift = np.linalg.norm(pivot - reference, axis=1)
        if not np.all(drift < 0.001):
            raise ValueError(f"Weapon pivot shifts in slot {slot}: {drift.max()}")
        print(f"Slot {slot}: {len(poses)} poses, maximum grip displacement {drift.max():.6f} model units")


if __name__ == "__main__":
    check((root / "pc/riku-practice/obj/AR_RIKU_KIT.mset").read_bytes())
