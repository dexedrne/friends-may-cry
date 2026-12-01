"""Fit the two raw body animation banks in Axel's friends.bin to his shared field rig."""
from pathlib import Path
import struct
from zipfile import ZipFile

import numpy as np

from normalize_axel import bones


def entries(data):
    if bytes(data[:4]) != b'BAR\x01':
        raise ValueError('Expected animation BAR')
    count, = struct.unpack_from('<I', data, 4)
    for kind, _, _, off, size in struct.iter_unpack('<HH4sII', data[16:16+16*count]):
        if size and off+size > len(data):
            raise ValueError('Invalid animation entry')
        if size:
            yield kind, data[off:off+size]


def normalize_tracks(pack, player, shared):
    output = bytearray(pack)
    for lane, (before, after) in enumerate(zip(player, shared, strict=True)):
        old, new = bones(before), bones(after)
        parents = [struct.unpack_from('<h', b, 4)[0] for b in old]
        ratios = []
        for j, parent in enumerate(parents):
            if parent >= j or parent < -1:
                raise ValueError('Invalid joint hierarchy')
            local = struct.unpack_from('<3f',new[j],16)[0] / struct.unpack_from('<3f',old[j],16)[0]
            ratios.append(local * (ratios[parent] if parent>=0 else 1.))
        old_y, = struct.unpack_from('<f',old[0],52)
        new_y, = struct.unpack_from('<f',new[0],52)
        start,end = struct.unpack_from('<II',output,32+lane*4)
        for _, clip in entries(memoryview(output)[start:end]):
            motion = next(m for kind,m in entries(clip) if kind==9)
            typ,_,_,_,joints,_,_,_,_,frames,offset,_ = struct.unpack_from('<12I',motion,144)
            if typ!=1 or joints!=len(parents) or 144+offset+frames*joints*64!=len(motion):
                raise ValueError('Unexpected raw motion format')
            pose = np.frombuffer(motion,'<f4',offset=144+offset).reshape(frames,joints,4,4)
            root_scale = np.linalg.norm(pose[:,0,0,:3],axis=1)
            if np.allclose(root_scale,1.,atol=1e-5):
                continue
            if not np.allclose(root_scale*ratios[0],1.,atol=1e-5):
                raise ValueError('Unexpected animated root scale')
            original = pose[:,:,3,:3].copy()
            pose[:,:, :3,:3] *= np.asarray(ratios)[None,:,None,None]
            for j,parent in enumerate(parents):
                if parent==-1:
                    pose[:,j,3,1] += new_y-old_y
                else:
                    displacement=(original[:,j]-original[:,parent])*ratios[parent]
                    pose[:,j,3,:3]=pose[:,parent,3,:3]+displacement
            positions=pose[:,:,3,:3]
            struct.pack_into('<3f',motion,192,*positions.min(axis=(0,1)))
            struct.pack_into('<3f',motion,208,*positions.max(axis=(0,1)))
    return output


if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive',type=Path)
    parser.add_argument('staging',type=Path)
    args=parser.parse_args()
    with ZipFile(args.archive) as z:
        look='dll/rmc/looks/'
        names=['obj/P_EX100.mdlx','obj/P_EX100_KH1F.mdlx']
        output=normalize_tracks(z.read(look+'axel/friends.bin'),
            [z.read(look+'axel/'+n) for n in names],[z.read(look+'xion/'+n) for n in names])
        dest=args.staging/(look+'axel/friends.bin')
        dest.parent.mkdir(parents=True,exist_ok=True)
        dest.write_bytes(output)
