import struct
import unittest

from select_bbs_motion import joint_names


class SkeletonTests(unittest.TestCase):
    def test_names_follow_clip_order_and_require_enough_complete_joints(self):
        model = bytearray(32 + 2 * 160)
        model[:4] = b"PMO\0"
        struct.pack_into("<I", model, 12, 16)
        struct.pack_into("<H", model, 24, 2)
        model[48:52] = b"Root"
        model[208:212] = b"Hand"
        self.assertEqual(joint_names(model, 2), ["Root", "Hand"])
        self.assertEqual(joint_names(model, 1), ["Root"])
        with self.assertRaisesRegex(ValueError, "needs 3 joints"):
            joint_names(model, 3)
        with self.assertRaisesRegex(ValueError, "truncated"):
            joint_names(model[:-1], 1)
