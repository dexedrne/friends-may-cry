import struct
import unittest

from select_bbs_motion import read_joints, joint_chain, key_values, sample_frames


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
        struct.pack_into("<H", model, 196, 0xffff)
        self.assertEqual(read_joints(model, 2), [("Root", None), ("Hand", 0)])
        with self.assertRaisesRegex(ValueError, r"clip 1, model 2"):
            read_joints(model, 1)
        with self.assertRaisesRegex(ValueError, r"clip 3, model 2"):
            read_joints(model, 3)
        with self.assertRaisesRegex(ValueError, "truncated"):
            read_joints(model[:-1], 2)
        for index in (0, 2):
            struct.pack_into("<H", model, 32, index)
            with self.assertRaisesRegex(ValueError, "bone index"):
                read_joints(model, 2)
        model[16:20] = bytes(4)
        with self.assertRaisesRegex(ValueError, "signature"):
            read_joints(model, 2)


    def test_weapon_chain_skips_other_hand_and_checks_for_ambiguous_or_invalid_rigs(self):
        joints = [("RightHand", 3), ("LeftHand", 2), ("Root", None), ("Arm", 2)]
        self.assertEqual(joint_chain(joints, "RightHand"), [2, 3, 0])
        for invalid, name in [(joints, "missing"), (joints + [("Arm", 2)], "Arm"),
                              ([("Arm", 1), ("Hand", 0)], "Hand")]:
            with self.assertRaises(ValueError):
                joint_chain(invalid, name)


class MotionCurveTests(unittest.TestCase):
    def test_dequantizes_dense_sparse_and_constant_keys(self):
        self.assertEqual(list(key_values(1, 4, -2, -2, b"")), [(0, -2)])
        dense = struct.pack("<3H", 0, 21845, 65535)
        self.assertEqual(list(key_values(3, 3, 2, -1, dense)), [(0, -1), (1, 0), (2, 2)])
        for frames, fmt, last in [(10, "<BHBH", 9), (300, "<4H", 299)]:
            sparse = struct.pack(fmt, 2, 65535, last, 0)
            self.assertEqual(list(key_values(2, frames, 2, -1, sparse)), [(2, 2), (last, -1)])

    def test_samples_sparse_keys_and_holds_channel_endpoints(self):
        result = list(sample_frames([(1, 2), (3, -2)], 5))
        self.assertEqual(result, list(enumerate([2, 2, 0, -2, -2])))
        self.assertEqual(list(sample_frames([(0, 4)], 3)), list(enumerate([4, 4, 4])))
        for points in ([], [(3, 1)], [(0, 1), (0, 2)], [(1, 1), (3, 1)]):
            with self.assertRaises(ValueError):
                list(sample_frames(points, 3))
