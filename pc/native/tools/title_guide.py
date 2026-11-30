"""Build a four-row English PC title overlay in a fresh directory."""
import argparse
from pathlib import Path
import struct

from PIL import Image


def update_sheet(image, english):
    image = image.convert("RGBA")
    english = english.convert("RGBA")
    scale, rem = divmod(image.width, 256)
    if rem or not scale or english.width != english.height or image.height != image.width:
        raise ValueError("Unexpected title label sheet dimensions")

    if english.size != image.size:
        english = english.resize(image.size, Image.Resampling.LANCZOS)

    def box(x, y, w, h):
        return (x*scale, y*scale, (x+w)*scale, (y+h)*scale)

    def glyph(x, y, w, h):
        return english.crop(box(x, y, w, h))

    # G and E from NEW GAME, D and O from LOAD. Open the top of O for U,
    # and take the straight vertical stroke of L for I.
    g = glyph(69, 37, 16, 16)
    u = glyph(18, 61, 15, 16)
    u.paste((0, 0, 0, 0), box(4, 0, 7, 5))
    i = glyph(2, 61, 4, 15)
    d = glyph(54, 61, 15, 16)
    e = glyph(127, 37, 14, 16)
    # Prepared RC3 sheets already have CHEATS in BACK's band.
    cheats = glyph(0, 137, 128, 17)
    image.paste((0, 0, 0, 0), box(0, 83, 128, 18))
    image.paste(cheats, (0, 83*scale))
    image.paste((0, 0, 0, 0), box(0, 137, 128, 17))
    x = 2*scale
    for letter in (g, u, i, d, e):
        image.paste(letter, (x, 137*scale))
        x += letter.width + 4*scale
    return image


def update_layout(data):
    bar = bytearray(data)
    if len(bar) < 48 or bar[:4] != b'BAR\1':
        raise ValueError("Expected a title BAR")
    z, size = struct.unpack_from('<II', bar, 40)
    if bar[z:z+4] != b'IMGZ' or bar[z+size:z+size+4] != b'RC3!':
        raise ValueError("Expected the prepared three-row title layout")
    count, = struct.unpack_from('<I', bar, z+12)
    if count not in (9, 12, 26, 28):
        raise ValueError("Unexpected texture count")
    for slot in range(8, min(count, 12)):
        off, length = struct.unpack_from('<II', bar, z+16+8*slot)
        at = z+off
        if off+length > size or length != 64+256*256*4 or bar[at:at+4] != b'IMGD':
            raise ValueError("Unexpected title word texture")
        pixels = slice(at+64, at+length)
        im = Image.frombytes("RGBA", (256, 256), bytes(bar[pixels]))
        if slot == 8:
            english = im
        bar[pixels] = update_sheet(im, english).tobytes()
    bar[z+size:z+size+4] = b'RC4!'
    return bytes(bar)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("pack", type=Path, help="Extracted private PC edition or prepared pc-title directory")
    p.add_argument("output", type=Path, help="New overlay directory")
    args = p.parse_args()
    args.output.mkdir()
    for name in ("title", "rmc01", "rmc12", "rmc34", "rmcsc"):
        rel = Path("menu/us") / (name + ".2ld")
        dst = args.output / rel
        dst.parent.mkdir(exist_ok=True, parents=True)
        dst.write_bytes(update_layout((args.pack / rel).read_bytes()))
        hd = Path("remastered") / rel
        (args.output / hd).mkdir(parents=True)
        with Image.open(args.pack / hd / "-8.png") as english:
            for slot in range(8, 12):
                sheet = hd / f"-{slot}.png"
                with Image.open(args.pack / sheet) as image:
                    update_sheet(image, english).save(args.output / sheet)


if __name__ == "__main__":
    main()
