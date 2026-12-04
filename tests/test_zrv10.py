import struct
import sys
import tempfile
import unittest
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from nef_to_dng import decode_nef
from verify_raw_compress import NEF12_CODES, NEF12_LENGTHS
from z12_to_dng import write_dng
from zrv_to_dng import dng_levels, zrv_effective_bits


def encode_nef(raw, seed=512):
    height, width = raw.shape
    vertical = [[seed, seed], [seed, seed]]
    encoded = ''
    for y in range(height):
        horizontal = [0, 0]
        for x in range(width):
            value = int(raw[y, x])
            predictor = vertical[y & 1][x] if x < 2 else horizontal[x & 1]
            difference = value - predictor
            if difference > 0:
                category = difference.bit_length()
                payload = difference
            elif difference < 0:
                category = (-difference).bit_length()
                payload = difference + (1 << category) - 1
            else:
                category = 0
                payload = 0
            length = NEF12_LENGTHS[category]
            prefix = NEF12_CODES[category] >> (14 - length)
            encoded += f'{prefix:0{length}b}'
            if category:
                encoded += f'{payload:0{category}b}'
            if x < 2:
                vertical[y & 1][x] = value
            horizontal[x & 1] = value
    encoded += '0' * (-len(encoded) % 8)
    return int(encoded, 2).to_bytes(len(encoded) // 8, 'big') if encoded else b''


def dng_tags(path):
    data = path.read_bytes()
    offset = struct.unpack_from('<I', data, 4)[0]
    count = struct.unpack_from('<H', data, offset)[0]
    tags = {}
    for index in range(count):
        entry = offset + 2 + index * 12
        tag, kind = struct.unpack_from('<HH', data, entry)
        if kind == 4:
            tags[tag] = struct.unpack_from('<I', data, entry + 8)[0]
    return tags


class Zrv10Tests(unittest.TestCase):
    def test_v13_effective_bits(self):
        header = [0] * 16
        header[1] = 13
        self.assertEqual(zrv_effective_bits(header), 12)
        header[15] = 10
        self.assertEqual(zrv_effective_bits(header), 10)
        header[15] = 12
        self.assertEqual(zrv_effective_bits(header), 12)

    def test_rejects_v1(self):
        header = [0] * 16
        header[1] = 1
        with self.assertRaisesRegex(ValueError, 'expected v13'):
            zrv_effective_bits(header)

    def test_scales_profile_levels_for_10bit(self):
        profile = {'black_level': 63, 'white_level': 4095}
        self.assertEqual(dng_levels(profile, None, 10), (15, 1023))
        self.assertEqual(dng_levels(profile, None, 12), (63, 4095))
        self.assertEqual(dng_levels(profile, 17, 10), (17, 1023))
        self.assertEqual(dng_levels(None, None, 10), (None, 1023))

    def test_nef_roundtrip_and_dng_levels(self):
        base = np.array([[0, 1023, 1, 1022], [1023, 0, 1022, 1]], dtype=np.uint16)
        expected = np.tile(base, (8, 4))
        stream = encode_nef(expected)
        decoded = decode_nef(stream, 16, 16, 512, 4)
        np.testing.assert_array_equal(decoded, expected)
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / 'frame.dng'
            write_dng(output, decoded, black_level=15, source_bits=10)
            tags = dng_tags(output)
            self.assertEqual(tags[50714], 15)
            self.assertEqual(tags[50717], 1023)
            self.assertIn(b'NIKON Z 6_2 RAW10\0', output.read_bytes())


if __name__ == '__main__':
    unittest.main()
