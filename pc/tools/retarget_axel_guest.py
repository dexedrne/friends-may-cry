"""Bake campaign Axel's raw combo body tracks onto the 62-joint Versus companion."""
import argparse
from pathlib import Path
import struct
from zipfile import ZipFile

import numpy as np

from normalize_axel_attacks import entries


# Source joints in guest hierarchy order, from the roots through each finger and toe.
LEFT_ARM = (75, 78, 79, 79, 84, 85, 88, 89, 92, 94, 95, 96,
            98, 99, 100, 102, 103, 104, 106, 107, 108, 86, 78)
CAMPAIGN_JOINT = (None, 0, 65, 66, 67, *LEFT_ARM, 137, 140,
                  *(i + 92 for i in LEFT_ARM), 2, 11, 12, 15, 17, 40, 41, 44, 46)
COMBO_SLOTS = ((604, 201), (608, 202), (616, 203), (724, 204), (728, 205), (732, 206))


GUARD_SLOT = (692, 215)


def rest_pose(body, expected):
    model = next(data for kind, data in entries(body) if kind == 4)
    count, _, offset = struct.unpack_from('<HHI', model, 160)
    if count != expected:
        raise ValueError(f'Expected {expected} joints, got {count}')
    world = np.empty((count, 4, 4))
    parents = []
    for i in range(count):
        index, _, parent, _, _, _, *srt = struct.unpack_from('<4hii12f', model, 144+offset+64*i)
        if index != i or not -1 <= parent < i:
            raise ValueError('Invalid skeleton hierarchy')
        parents.append(parent)
        a, b, c = np.cos(srt[4:7])
        d, e, f = np.sin(srt[4:7])
        local = np.eye(4)
        local[:3,:3] = np.array(((c*b, c*e*d-f*a, c*e*a+f*d),
                                  (f*b, f*e*d+c*a, f*e*a-c*d), (-e, b*d, b*a))) * srt[:3]
        local[:3,3] = srt[8:11]
        world[i] = local if parent < 0 else world[parent] @ local
    return parents, world


def read_track(raw, bones):
    kind, count, frames, off = (struct.unpack_from('<I',raw,i)[0] for i in (144,160,180,184))
    if kind != 1 or count != bones or not frames or 144+off+64*frames*bones != len(raw):
        raise ValueError('Invalid raw campaign track')
    return np.frombuffer(raw, '<f4', offset=144+off).reshape(frames,bones,4,4).transpose(0,1,3,2)


def body_track(pose, source, parents, guest):
    frames = len(pose)
    result = np.tile(guest,(frames,1,1,1))
    for j, src in enumerate(CAMPAIGN_JOINT):
        if src is None:
            continue
        parent = parents[j]
        local = np.linalg.solve(guest[parent],guest[j])
        result[:,j] = result[:,parent] @ local
        result[:,j,:3,:3] = pose[:,src,:3,:3] @ np.linalg.solve(source[src,:3,:3],guest[j,:3,:3])
        if j == 1:  # The companion has a ground root above its animated pelvis in the hierarchy.
            result[:,j,:3,3] += pose[:,src,:3,3]-source[src,:3,3]
    return result


def encode_track(raw,result):
    off, = struct.unpack_from('<I',raw,184)
    if not np.isfinite(result).all() or not np.allclose(result[:,:,3,:], [0,0,0,1]):
        raise ValueError('Invalid guest transforms')
    encoded = result.transpose(0,1,3,2).astype('<f4').tobytes()
    header = bytearray(raw[:144+off])
    struct.pack_into('<I',header,152,off+len(encoded))
    struct.pack_into('<I',header,160,result.shape[1])
    for pos,func in ((192,np.min),(208,np.max)):
        struct.pack_into('<3f',header,pos,*func(result[:,:,:3,3],axis=(0,1)))
    return header+encoded


def guard_grip(body, poses, finger, wrist):
    # Both Axel meshes retain the same glove vertex (group 11, packet 259, node 12).
    # The two skin influences use different joints and weights on the companion rig.
    mesh = next(data for kind,data in entries(body) if kind==4)
    local = np.array([struct.unpack_from('<4f',mesh,offset) for offset in (5729408,5729104)])
    if not np.isfinite(local).all() or not np.isclose(local[:,3].sum(),1):
        raise ValueError('Invalid Axel glove vertex weights')
    return poses[:,finger] @ local[0] + poses[:,wrist] @ local[1]


def bake(archive, output):
    with ZipFile(archive) as pack:
        campaign_mesh = pack.read('dll/rmc/looks/axel/obj/P_EX100.mdlx')
        guest_mesh = pack.read('obj/MP_AXEL_RTN.mdlx')
        _, source = rest_pose(campaign_mesh,229)
        parents, guest = rest_pose(guest_mesh,len(CAMPAIGN_JOINT))
        data = pack.read('dll/rmc/looks/axel/friends.bin')
    offsets = struct.unpack_from('<5I',data,32)
    # Socket 51 follows campaign joint 178. The companion script attaches at wrist 35.
    basis = np.eye(4)
    basis[:3,:3] = np.linalg.solve(guest[51,:3,:3],source[178,:3,:3])
    output.mkdir(parents=True,exist_ok=True)
    for src, dst in (*COMBO_SLOTS, GUARD_SLOT):
        body_frames = None
        for lane in (0,2):
            bank = data[offsets[lane]:offsets[lane+1]]
            kind, _, _, pos, size = struct.unpack_from('<HH4sII',bank,16+16*src)
            if kind != 17 or not size or pos+size > len(bank):
                raise ValueError(f'Missing campaign slot {src} on lane {lane}')
            raw = next(item for kind,item in entries(bank[pos:pos+size]) if kind==9)
            if lane==0:
                campaign = read_track(raw,len(source))
                track = body_track(campaign,source,parents,guest)
                if (src,dst)==GUARD_SLOT:
                    anchor = campaign[:,178].astype(float,copy=True)
                    shift = guard_grip(guest_mesh,track,49,35) - guard_grip(campaign_mesh,campaign,198,177)
                    anchor[:,:3,3] += shift[:,:3]
                    weapon_from_wrist = np.linalg.solve(track[:,35],anchor)
                else:
                    weapon_from_wrist = np.linalg.solve(track[:,35],track[:,51]) @ basis
                body_frames = len(track)
                path = output/f'{dst}.motion'
            else:
                weapon = read_track(raw,12)
                if len(weapon) != body_frames:
                    raise ValueError(f'Body and weapon frame counts differ at slot {src}')
                track = weapon_from_wrist[:,None] @ weapon
                path = output/f'{dst}-chakram.motion'
            path.write_bytes(encode_track(raw,track))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive',type=Path)
    parser.add_argument('output',type=Path)
    args = parser.parse_args()
    bake(args.archive,args.output)
