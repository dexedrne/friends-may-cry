"""Extend the prepared four-row phone or PC overlay. Write only changed files."""
import argparse
import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def sheet(image):
    im = image.convert("RGBA")
    scale = im.width // 256
    if not scale or im.size != (256 * scale, 256 * scale):
        raise ValueError("Unsupported word atlas")
    word = Image.new("RGBA", (256 * scale, 21 * scale))
    font = ImageFont.load_default(size=19 * scale)
    ImageDraw.Draw(word).text((2 * scale, 3 * scale), "MULTIPLAYER", anchor="lt",
                              font=font, fill="white", stroke_width=scale, stroke_fill="#7b94b8")
    im.paste(word.crop((0,0,128*scale,21*scale)), (0, 209 * scale))
    return im


def layout(data):
    bar = bytearray(data)
    z, size = struct.unpack_from("<II", bar, 40)
    if bar[:4] != b"BAR\1" or bar[z+size:z+size+4] != b"RC4!":
        raise ValueError("Apply the four-row UI overlay first")
    length, = struct.unpack_from("<I", bar, 28)
    lay = bar[48:48+length]
    if struct.unpack_from("<6I", lay, 8) != (105, 32, 20, 2552, 8, 2952):
        raise ValueError("Unexpected LAYD tables")
    offsets = struct.unpack_from("<8I", lay, 2952)
    start = offsets[7]
    seq = lay[start:79092]
    if seq[:4] != b"SEQD" or struct.unpack_from("<4i", seq, 48+26*44+4) != (0,133,255,153):
        raise ValueError("Unexpected Guide sprite")
    struct.pack_into("<4i", seq, 48+26*44+4, 0,209,255,229)
    tables = len(lay)
    lay.extend(struct.pack("<9I", *offsets, tables+36))
    lay.extend(seq)
    struct.pack_into("<II", lay, 24, 9, tables)
    props = []
    groups = []
    for group in range(20):
        source = {0:19, 1:3, 18:19, 10:11, 12:13, 15:16}.get(group, group)
        first, count = struct.unpack_from("<HH", lay, 2552+20*source)
        rows = []
        for j in range(first, first+count):
            tex, anim, part, delay, x, y = struct.unpack_from("<6i", lay, 32+24*j)
            if y in (308,336,364,392):
                new_y = 305 + (y-308)//28*22
                rows.append((tex, anim, part, delay, x, new_y))
                if y==392 and part in (16,20,12):
                    rows.append((tex, 8, part, delay, x, 393))
                if group==0 and part==5:
                    rows[-1]=(tex, 8, part, delay, x, 393)
            else:
                rows.append((tex, anim, part, delay, x, y))
        if rows not in groups:
            groups.append(rows)
            at = len(props)
            props.extend(rows)
        else:
            at = sum(map(len, groups[:groups.index(rows)]))
        struct.pack_into("<HH", lay, 2552+20*group, at, len(rows))
    if len(props)>105:
        raise ValueError("Title property capacity exceeded")
    for i, row in enumerate(props):
        struct.pack_into("<6i", lay, 32+24*i, *row)
    for slot in range(8,min(12,struct.unpack_from("<I",bar,z+12)[0])):
        off,n=struct.unpack_from("<II",bar,z+16+8*slot)
        if n!=64+256*256*4 or off+n>size:
            raise ValueError("Unexpected IMGD")
        at=z+off+64
        bar[at:at+n-64]=sheet(Image.frombytes("RGBA",(256,256),bytes(bar[at:at+n-64]))).tobytes()
    bar[z+size:z+size+4]=b"RC5!"
    new_z=(48+len(lay)+15)&~15
    struct.pack_into("<I",bar,28,len(lay))
    struct.pack_into("<I",bar,40,new_z)
    return bar[:48]+lay+bytes(new_z-48-len(lay))+bar[z:]


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("overlay",type=Path)
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    files=sorted(args.overlay.rglob("*.2ld"))
    args.output.mkdir()
    for src in files:
        dst=args.output/src.relative_to(args.overlay)
        if src.is_file():
            dst.parent.mkdir(parents=True,exist_ok=True)
            dst.write_bytes(layout(src.read_bytes()))
        else:
            for slot in range(8,12):
                name=f"-{slot}.png"
                if (src/name).exists():
                    dst.mkdir(parents=True,exist_ok=True)
                    with Image.open(src/name) as im:
                        sheet(im).save(dst/name)


if __name__=="__main__":
    main()
