"""Check PAM clip extraction with out-of-order and shared animation offsets."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

TOOL = Path(__file__).resolve().parents[1] / "pc/tools/select_bbs_motion.py"


class MotionSelection(unittest.TestCase):
    def test_track_inventory(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "tracks.pam"
            for frames in (4, 256):
                width = 2 if frames > 255 else 1
                clip = struct.pack("<HBBHBBHHH", 1, 30, 0, 0, 1, 0, frames, 0, 0b111)
                for keys, payload in ((1, b""), (frames, bytes(frames * 2)), (2, bytes(2 * (width + 2)))):
                    clip += bytes(8) + keys.to_bytes(width, "little") + payload
                directory = struct.pack("<4sI8xI12s", b"PAM\0", 1, 32, b"motion")
                source.write_bytes(directory + clip)
                command = [sys.executable, TOOL, source, "--clip", "0", "--tracks"]
                self.assertEqual(subprocess.check_output(command, text=True).splitlines(),
                                 ["bone\tchannel\tkeys", "0\ttx\t1", f"0\tty\t{frames}", "0\ttz\t2"])
                source.write_bytes(directory + clip[:-1])
                self.assertIn("truncated keyframes", subprocess.run(command, capture_output=True, text=True).stderr)

    def test_extract_by_index(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "source.pam"
            out = source.with_name("selected.pam")
            header = struct.pack("<4sI6xH", b"PAM\0", 3, 1)
            clip = struct.pack("<HBBHBBHH", 1, 30, 0, 9, 1, 0, 10, 0) + bytes(2)
            directory = b"".join(struct.pack("<I12s", offset, name) for offset, name in
                                 [(78, b"second"), (64, b"first"), (64, b"alias")])
            original = header + directory + clip + clip
            source.write_bytes(original)
            command = [sys.executable, TOOL, source]
            listing = subprocess.check_output(command, text=True)
            self.assertIn("2\talias\t10\t30\t1", listing)
            subprocess.run(command + ["--clip", "2", "--out", out], check=True)
            self.assertEqual(out.read_bytes(), header[:4] + struct.pack("<I", 1) + header[8:] +
                             struct.pack("<I12s", 32, b"alias") + clip)
            for index, output in [(1, source), (3, out.with_suffix(".invalid"))]:
                result = subprocess.run(command + ["--clip", str(index), "--out", output], capture_output=True)
                self.assertNotEqual(result.returncode, 0)
            self.assertEqual(source.read_bytes(), original)


if __name__ == "__main__":
    unittest.main()
