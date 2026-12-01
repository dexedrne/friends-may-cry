import struct
import unittest

from select_bbs_motion import joint_names, key_values


class SkeletonTests(unittest.TestCase):
    def test_names_follow_bone_indices_and_require_a_matching_skeleton(self):
        model = bytearray(32 + 2 * 160)
        model[:4] = b"PMO\0"
        struct.pack_into("<I", model, 12, 16)
        struct.pack_into("<H", model, 24, 2)
        model[16:20] = b"BON\0"
        struct.pack_into("<H", model, 32, 1)
        model[48:52] = b"Hand"
        model[208:212] = b"Root"
        self.assertEqual(joint_names(model, 2), ["Root", "Hand"])
        with self.assertRaisesRegex(ValueError, r"clip 1, model 2"):
            joint_names(model, 1)
        with self.assertRaisesRegex(ValueError, r"clip 3, model 2"):
            joint_names(model, 3)
        with self.assertRaisesRegex(ValueError, "truncated"):
            joint_names(model[:-1], 2)
        for index in (0, 2):
            struct.pack_into("<H", model, 32, index)
            with self.assertRaisesRegex(ValueError, "bone index"):
                joint_names(model, 2)
        model[16:20] = bytes(4)
        with self.assertRaisesRegex(ValueError, "signature"):
            joint_names(model, 2)


class MotionCurveTests(unittest.TestCase):
    def test_dequantizes_dense_sparse_and_constant_keys(self):
        self.assertEqual(list(key_values(1, 4, -2, -2, b"")), [(0, -2)])
        dense = struct.pack("<3H", 0, 21845, 65535)
        self.assertEqual(list(key_values(3, 3, 2, -1, dense)), [(0, -1), (1, 0), (2, 2)])
        for frames, fmt, last in [(10, "<BHBH", 9), (300, "<4H", 299)]:
            sparse = struct.pack(fmt, 2, 65535, last, 0)
            self.assertEqual(list(key_values(2, frames, 2, -1, sparse)), [(2, 2), (last, -1)])
