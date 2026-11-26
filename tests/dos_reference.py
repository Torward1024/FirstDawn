"""Synthetic DOS save and load-module checks. The private reference pair is optional."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_dos_reference import driver_header, saved_city


class ReferenceTests(unittest.TestCase):
    def test_named_city_in_last_slot(self):
        image = bytearray(37856)
        struct.pack_into("<6h", image, 0, 47, 2, 0, 0, -2070, 3)
        city = 0x1508 + 127 * 28
        image[city + 4:city + 8] = bytes((79, 49, 0, 7))
        image[city + 11] = 2
        image[city + 22] = 255
        index = 0x6970 + 13 * 255
        image[index:index + 4] = b"Port"
        self.assertEqual(saved_city(image, 127), dict(turn=47, player=2, year=-2070, difficulty=3,
                         x=79, y=49, city="Port", population=7, city_owner=2))
        image[city + 6] = 255
        with self.assertRaises(ValueError):
            saved_city(image, 127)
        with self.assertRaises(ValueError):
            saved_city(image[:100], 0)

    def test_driver_offsets_relative_to_mz_header(self):
        image = bytearray(256)
        image[:2] = b"MZ"
        struct.pack_into("<H", image, 8, 2)
        image[48:68] = b"synthetic driver    "
        struct.pack_into("<7H", image, 72, 0, 8, 40, 100, 2, 80, 93)
        result = driver_header(image)
        self.assertEqual(result["exports"], [80, 93])
        self.assertEqual(result["data_bytes"], 40)
        struct.pack_into("<H", image, 84, 255)
        with self.assertRaises(ValueError):
            driver_header(image)
        with self.assertRaises(ValueError):
            driver_header(image[:44])


if __name__ == "__main__":
    unittest.main()
