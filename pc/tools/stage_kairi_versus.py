"""Stage Kairi's native companion assets for a Windows OpenKH preview."""
import argparse
from pathlib import Path
from zipfile import ZipFile

from build_axel_guest import directory, get


def stage(preview, native, output):
    companion = "MP_KAIRI_RTN"
    assets = {}
    for extension, expected in (("mdlx", {3, 4, 7}), ("mset", {17}), ("a.us", {18, 34})):
        path = f"obj/{companion}.{extension}"
        data = (native / path).read_bytes()
        if not expected <= {kind for kind, *_ in directory(data)}:
            raise ValueError(f"Missing companion BAR entries in {path}")
        if extension == "mset" and not all(get(data, slot) for slot in range(201, 207)):
            raise ValueError("Missing Kairi companion combo motions")
        assets[path] = data

    effects = f"remastered/obj/{companion}.a.us"
    for index in range(8):
        path = f"{effects}/-{index}.dds"
        assets[path] = (native / path).read_bytes()
    voice = f"{effects}/voice/battle/us/xion"
    assets[voice] = (native / voice).read_bytes()
    if not assets[voice].startswith(b"SEDBSSCF"):
        raise ValueError("Missing Kairi companion voice bank")

    with ZipFile(preview) as pack:
        for index in range(4):
            name = f"-{index}.dds"
            assets[f"remastered/obj/{companion}.mdlx/{name}"] = pack.read(
                f"dll/rmc/looks/kairi/remastered/obj/P_EX100.mdlx/{name}"
            )
        manifest = pack.read("mod.yml").decode("utf-8")
        if set(assets) & set(pack.namelist()):
            raise ValueError("Base preview already contains Kairi Versus assets")
    if any(not data.startswith(b"DDS ") for name, data in assets.items() if name.endswith(".dds")):
        raise ValueError("Missing Kairi companion textures")

    entries = []
    for name, data in sorted(assets.items()):
        path = output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        entries.append(f"- name: {name}\n  method: copy\n  source:\n  - name: {name}\n")
    (output / "mod.yml").write_text(manifest.rstrip() + "\n" + "".join(entries), encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("preview", type=Path, help="base OpenKH ZIP with Kairi's player look")
    parser.add_argument("native", type=Path, help="native rmc directory with Kairi's companion kit and voice")
    parser.add_argument("output", type=Path, help="OpenKH staging directory")
    args = parser.parse_args()
    stage(args.preview, args.native, args.output)
