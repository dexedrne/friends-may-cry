"""List a BBS PAM's clips or copy one clip into a new single-motion PAM."""
import argparse
from pathlib import Path
import struct


def read_entries(data):
    if len(data) < 16 or data[:4] != b"PAM\0":
        raise ValueError("expected a Birth by Sleep PAM file")
    count, = struct.unpack_from("<I", data, 4)
    end = 16 + count * 16
    if end > len(data):
        raise ValueError("truncated animation directory")
    entries = list(struct.iter_unpack("<I12s", data[16:end]))
    for offset, _ in entries:
        if not end <= offset <= len(data) - 12:
            raise ValueError(f"animation header outside file at {offset}")
    return entries


def motion_tracks(clip):
    bones, frames = struct.unpack_from("<BxH", clip, 6)
    width = 2 if frames > 255 else 1
    cursor = 12 + 2 * bones
    if cursor > len(clip):
        raise ValueError("truncated bone flags")
    axes = ("tx", "ty", "tz", "rx", "ry", "rz", "sx", "sy", "sz")
    for bone, (flags,) in enumerate(struct.iter_unpack("<H", clip[12:cursor])):
        for bit, axis in enumerate(axes):
            if not flags & (1 << bit):
                continue
            cursor += 8  # Two floating-point channel bounds precede the key count.
            if cursor + width > len(clip):
                raise ValueError(f"truncated channel header at bone {bone} {axis}")
            keys = int.from_bytes(clip[cursor:cursor + width], "little")
            cursor += width
            if keys != 1:
                cursor += keys * (2 if keys == frames else 2 + width)
            if cursor > len(clip):
                raise ValueError(f"truncated keyframes at bone {bone} {axis}")
            yield bone, axis, keys


def joint_names(model, animated_bones):
    if len(model) < 16 or model[:4] != b"PMO\0":
        raise ValueError("expected a Birth by Sleep PMO model")
    offset, = struct.unpack_from("<I", model, 12)
    if not offset:
        raise ValueError("model has no skeleton")
    if offset < 16 or offset + 16 > len(model):
        raise ValueError("skeleton header outside model")
    count, = struct.unpack_from("<H", model, offset + 8)
    start = offset + 16
    if start + count * 160 > len(model):
        raise ValueError("truncated skeleton joint table")
    if count < animated_bones:
        raise ValueError(f"clip needs {animated_bones} joints but model has {count}")
    return [model[pos + 16:pos + 32].partition(b"\0")[0].decode("ascii", "backslashreplace")
            for pos in range(start, start + animated_bones * 160, 160)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pam", type=Path)
    parser.add_argument("--clip", type=int, help="zero-based clip number")
    parser.add_argument("--out", type=Path, help="new PAM file for the selected clip")
    parser.add_argument("--tracks", action="store_true", help="list the selected clip's bone channels and key counts")
    parser.add_argument("--model", type=Path, help="show PMO joint names alongside the selected clip's tracks")
    args = parser.parse_args()
    if args.model and not args.tracks:
        parser.error("--model requires --tracks")
    if (args.clip is not None) != bool(args.out or args.tracks) or (args.out and args.tracks):
        parser.error("use --clip with either --out or --tracks")
    try:
        data = args.pam.read_bytes()
        entries = read_entries(data)
        if args.clip is None:
            print("index\tname\tframes\tfps\tbones")
            for index, (offset, name) in enumerate(entries):
                fps, bones, frames = struct.unpack_from("<B3xBxH", data, offset + 2)
                label = name.partition(b"\0")[0].decode("ascii", errors="backslashreplace")
                print(f"{index}\t{label}\t{frames}\t{fps}\t{bones}")
        else:
            if not 0 <= args.clip < len(entries):
                raise ValueError("clip index outside animation directory")
            start, name = entries[args.clip]
            end = min((offset for offset, _ in entries if offset > start), default=len(data))
            if args.tracks:
                tracks = list(motion_tracks(memoryview(data)[start:end]))
                names = joint_names(args.model.read_bytes(), data[start + 6]) if args.model else None
                print("bone\tchannel\tkeys" + ("\tjoint" if names is not None else ""))
                for bone, axis, keys in tracks:
                    print(f"{bone}\t{axis}\t{keys}" + (f"\t{names[bone]}" if names is not None else ""))
                return
            header = data[:4] + struct.pack("<I", 1) + data[8:16]
            result = header + struct.pack("<I12s", 32, name) + data[start:end]
            with args.out.open("xb") as output:
                output.write(result)
    except (OSError, ValueError, struct.error) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")


if __name__ == "__main__":
    main()
