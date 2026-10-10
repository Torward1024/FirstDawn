"""Independent synthetic EXEPACK fixtures; no proprietary files are read in CI."""
from pathlib import Path
import importlib.util
import struct
import unittest

spec = importlib.util.spec_from_file_location("civ_tables", Path(__file__).parents[1] / "tools/read_civ1_tables.py")
tables = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tables)


def packed_image(prefix, commands, output_size=32):
    stream = prefix + commands
    stream += b"\xff" * ((-len(stream)) % 16)
    header = [0x5A4D, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, len(stream) // 16, 0, 0]
    return struct.pack("<14H", *header) + b"\0" * 4 + stream + struct.pack("<8H", 0, 0, 0, 0, 0, 0, output_size // 16, 0x4252)


class TablesTests(unittest.TestCase):
    def test_fill_literal_and_prefix(self):
        # Decoding proceeds backwards: four literals, a fill, then a prefix.
        exe = packed_image(b"PFX!", b"z" + struct.pack("<HB", 24, 0xB1) + b"ABCD" + struct.pack("<HB", 4, 0xB2))
        self.assertEqual(tables.unpack_exepack(exe), b"PFX!" + b"z" * 24 + b"ABCD")

    def test_terminal_literal(self):
        self.assertEqual(tables.unpack_exepack(packed_image(b"", b"q" * 32 + struct.pack("<HB", 32, 0xB3))), b"q" * 32)

    def test_invalid_streams(self):
        cases = [b"", b"MZ" + b"\0" * 26,
                 packed_image(b"", struct.pack("<HB", 0, 0xB1)),
                 packed_image(b"", b"x" + struct.pack("<HB", 33, 0xB1)),
                 packed_image(b"", struct.pack("<HB", 32, 0xB3)),
                 packed_image(b"", b"x" + struct.pack("<HB", 32, 0xA1)),
                 packed_image(b"wrong prefix", b"x" + struct.pack("<HB", 32, 0xB1))]
        for case in cases:
            with self.subTest(case=case), self.assertRaises(ValueError):
                tables.unpack_exepack(case)

    def test_signed_rows_and_bounds(self):
        fixture = b"AAA\0" + struct.pack("<bb", -1, 3) + b"BBB\0" + struct.pack("<bb", 2, -1)
        rows = tables.read_rows(fixture, 0, 2, 6, 4, "<bb")
        self.assertEqual(rows[1], {"index": 1, "name": "BBB", "values": [2, -1]})
        with self.assertRaises(ValueError):
            tables.read_rows(fixture[:-1], 0, 2, 6, 4, "<bb")
        with self.assertRaises(ValueError):
            tables.read_rows(b"\xff\0\0\0\0\0", 0, 1, 6, 4, "<bb")

    def test_unknown_revision_rejected(self):
        with self.assertRaisesRegex(ValueError, "Unrecognized"):
            tables.catalog(packed_image(b"", b"x" + struct.pack("<HB", 32, 0xB1)))


if __name__ == "__main__":
    unittest.main()
