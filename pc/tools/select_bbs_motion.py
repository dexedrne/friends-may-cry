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
            if cursor + 8 + width > len(clip):
                raise ValueError(f"truncated channel header at bone {bone} {axis}")
            maximum, minimum = struct.unpack_from("<ff", clip, cursor)
            cursor += 8
            keys = int.from_bytes(clip[cursor:cursor + width], "little")
            cursor += width
            start = cursor
            if keys != 1:
                cursor += keys * (2 if keys == frames else 2 + width)
            if cursor > len(clip):
                raise ValueError(f"truncated keyframes at bone {bone} {axis}")
            yield bone, axis, keys, maximum, minimum, clip[start:cursor]


def key_values(keys, frames, maximum, minimum, payload):
    if keys == 1:
        yield 0, maximum
        return
    if keys == frames:
        entries = ((frame, value) for frame, (value,) in enumerate(struct.iter_unpack("<H", payload)))
    else:
        entries = struct.iter_unpack("<HH" if frames > 255 else "<BH", payload)
    for frame, value in entries:
        yield frame, minimum + (maximum - minimum) * value / 65535


def sample_frames(points, frames):
    points = iter(points)
    first = next(points, None)
    if first is None:
        raise ValueError("animated channel has no keys")
    last_frame, last_value = first
    if not 0 <= last_frame < frames:
        raise ValueError("first key outside clip")
    for frame in range(last_frame):
        yield frame, last_value
    for end, value in points:
        if not last_frame < end < frames:
            raise ValueError("keyframes must increase within the clip")
        for frame in range(last_frame, end):
            weight = (frame - last_frame) / (end - last_frame)
            yield frame, last_value + weight * (value - last_value)
        last_frame, last_value = end, value
    for frame in range(last_frame, frames):
        yield frame, last_value


def read_joints(model, animated_bones):
    if len(model) < 16 or model[:4] != b"PMO\0":
        raise ValueError("expected a Birth by Sleep PMO model")
    offset, = struct.unpack_from("<I", model, 12)
    if not offset:
        raise ValueError("model has no skeleton")
    if offset < 16 or offset + 16 > len(model):
        raise ValueError("skeleton header outside model")
    if model[offset:offset + 4] != b"BON\0":
        raise ValueError("invalid PMO skeleton signature")
    count, = struct.unpack_from("<H", model, offset + 8)
    start = offset + 16
    if start + count * 160 > len(model):
        raise ValueError("truncated skeleton joint table")
    if count != animated_bones:
        raise ValueError(f"bone count mismatch (clip {animated_bones}, model {count})")
    joints = [None] * count
    for pos in range(start, start + count * 160, 160):
        index, parent = struct.unpack_from("<H2xH", model, pos)
        if index >= count or joints[index] is not None:
            raise ValueError(f"invalid or repeated PMO bone index {index}")
        if parent != 0xffff and parent >= count:
            raise ValueError(f"invalid PMO parent {parent} for bone {index}")
        name = model[pos + 16:pos + 32].partition(b"\0")[0].decode("ascii", "backslashreplace")
        joints[index] = (name, None if parent == 0xffff else parent)
    return joints


def joint_chain(joints, name):
    matches = [i for i, (joint, _) in enumerate(joints) if joint == name]
    if len(matches) != 1:
        raise ValueError(f"expected one joint named {name!r}, found {len(matches)}")
    index = matches[0]
    chain = []
    while index is not None:
        if index in chain:
            raise ValueError(f"cycle in PMO skeleton at bone {index}")
        chain.append(index)
        index = joints[index][1]
    return chain[::-1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pam", type=Path)
    parser.add_argument("--clip", type=int, help="zero-based clip number")
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--out", type=Path, help="new PAM file for the selected clip")
    action.add_argument("--tracks", action="store_true", help="list the selected clip's bone channels and key counts")
    action.add_argument("--keys", action="store_true", help="export the selected clip's decoded keyframes as TSV")
    action.add_argument("--samples", action="store_true", help="sample animated channels on every source frame as TSV")
    parser.add_argument("--model", type=Path, help="show PMO joint names alongside the selected clip's tracks")
    parser.add_argument("--joint-chain", metavar="NAME", help="show animated channels from the root through this exact PMO joint")
    args = parser.parse_args()
    if args.joint_chain is not None and not args.model:
        parser.error("--joint-chain requires --model")
    values_requested = args.keys or args.samples
    if args.model and not (args.tracks or values_requested):
        parser.error("--model requires --tracks, --keys or --samples")
    if (args.clip is not None) != bool(args.out or args.tracks or values_requested):
        parser.error("use --clip with one of --out, --tracks, --keys or --samples")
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
            if args.tracks or values_requested:
                tracks = list(motion_tracks(memoryview(data)[start:end]))
                joints = read_joints(args.model.read_bytes(), data[start + 6]) if args.model else None
                if args.joint_chain is not None:
                    chain = joint_chain(joints, args.joint_chain)
                    tracks = [track for bone in chain for track in tracks if track[0] == bone]
                frames, = struct.unpack_from("<H", data, start + 8)
                header = "bone\tchannel\tframe\tvalue" if values_requested else "bone\tchannel\tkeys"
                print(header + ("\tjoint" if joints is not None else ""))
                for bone, axis, keys, maximum, minimum, payload in tracks:
                    label = f"\t{joints[bone][0]}" if joints is not None else ""
                    if values_requested:
                        values = key_values(keys, frames, maximum, minimum, payload)
                        if args.samples:
                            values = sample_frames(values, frames)
                        for frame, value in values:
                            print(f"{bone}\t{axis}\t{frame}\t{value:.9g}{label}")
                    else:
                        print(f"{bone}\t{axis}\t{keys}{label}")
                return
            header = data[:4] + struct.pack("<I", 1) + data[8:16]
            result = header + struct.pack("<I12s", 32, name) + data[start:end]
            with args.out.open("xb") as output:
                output.write(result)
    except (OSError, ValueError, struct.error) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")


if __name__ == "__main__":
    main()
