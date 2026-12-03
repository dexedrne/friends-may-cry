"""Check Riku's weapon pivot relative to the grip through the three ground swings."""
import argparse
from pathlib import Path
from zipfile import ZipFile
import struct
import sys

import numpy as np

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "pc/tools"))
from normalize_axel_attacks import entries
from retarget_axel_guest import read_track, rest_pose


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
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", type=Path, help="also check all eight Windows model hierarchies and effects archives")
    args = parser.parse_args()
    shared = root / "pc/riku-practice"
    motion = (shared / "obj/AR_RIKU_KIT.mset").read_bytes()
    if args.package:
        with ZipFile(args.package) as package:
            for member in ("obj/AR_RIKU_KIT.mset", "roster/riku-shared.bin"):
                if package.read(member) != (shared / member).read_bytes():
                    raise ValueError(f"Shared Riku combat data differs in {member}")
            parents, _ = rest_pose(package.read("obj/AR_N_EX940_BTL.mdlx"), 227)
            for side in ("AR", "AG"):
                for appearance in ("N_EX940_BTL", "SOLO_RIKU", "SOLO_RIKU_KH2", "SOLO_RIKU_DARK"):
                    body = f"obj/{side}_{appearance}.mdlx"
                    hierarchy, pose = rest_pose(package.read(body), 227)
                    if hierarchy != parents or not np.isfinite(pose).all():
                        raise ValueError(f"Incompatible Riku rig in {body}")
                    effects = f"obj/{side}_{appearance}.a.us"
                    with package.open(effects) as data:
                        if data.read(4) != b"BAR\x01":
                            raise ValueError(f"Invalid Riku effects archive {effects}")
            print("All eight player and companion bodies match the shared 227-joint hierarchy and have effects archives.")
    check(motion)
