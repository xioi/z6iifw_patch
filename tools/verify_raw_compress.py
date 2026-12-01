#!/usr/bin/env python3
"""Independently decode and verify one Nikon F0 compressed RAW frame."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

import numpy as np

NEF14_CODES = (0x3e00, 0x3f00, 0x3d00, 0x3800, 0x3000, 0x2000, 0x1000, 0,
               0x1800, 0x2800, 0x3400, 0x3a00, 0x3c00, 0x3f80, 0x3fc0)
NEF14_LENGTHS = (6, 7, 6, 5, 4, 3, 3, 2, 3, 3, 4, 5, 6, 8, 8)
NEF12_CODES = (0x3c00, 0x3800, 0x3000, 0x2000, 0x1000, 0, 0x1800, 0x2800,
               0x3400, 0x3a00, 0x3e00, 0x3f00, 0x3f80, 0, 0)
NEF12_LENGTHS = (5, 5, 4, 3, 3, 2, 3, 3, 4, 5, 6, 7, 7, 0, 0)


def prefix_table(version):
    codes, lengths = (NEF12_CODES, NEF12_LENGTHS) if version >= 4 else (NEF14_CODES, NEF14_LENGTHS)
    table = [(0, 0)] * 256
    for category, (code, length) in enumerate(zip(codes, lengths)):
        if not length:
            continue
        code >>= 14 - length
        for prefix in range(code << (8 - length), (code + 1) << (8 - length)):
            table[prefix] = (length, category)
    return table


class Bits:
    def __init__(self, data):
        self.data = data
        self.position = 0

    def read(self, count):
        if count == 0:
            return 0
        if self.position + count > len(self.data) * 8:
            raise ValueError('Truncated F0 bitstream')
        value = 0
        for _ in range(count):
            value = value << 1 | ((self.data[self.position >> 3] >> (7 - (self.position & 7))) & 1)
            self.position += 1
        return value

    def peek(self, count):
        position = self.position
        available = min(count, len(self.data) * 8 - position)
        value = self.read(available) << (count - available)
        self.position = position
        return value


def read_z12(path):
    data = path.read_bytes()
    if len(data) < 80:
        raise ValueError('Z12 is too short')
    header = struct.unpack_from('<16I', data)
    if header[0] != 0x5236325A or header[1] != 1 or header[2] != 64:
        raise ValueError('Invalid Z12 header')
    if header[15] != (~header[0] & 0xFFFFFFFF):
        raise ValueError('Invalid Z12 footer magic')
    width, height, bits, pitch, frame_bytes = header[3:8]
    magic, sequence, size, source = struct.unpack_from('<4I', data, 64)
    if magic != 0x46323152 or size != frame_bytes or len(data) != 80 + size:
        raise ValueError('Expected exactly one complete Z12 frame')
    if bits != 12 or width % 2 or pitch < (width * 12 + 7) // 8:
        raise ValueError('Unsupported Z12 geometry')
    rows = np.frombuffer(data[80:], dtype=np.uint8).reshape(height, pitch)
    used = (width * 12 + 7) // 8
    packed = rows[:, :used].reshape(height, width // 2, 3).astype(np.uint16)
    raw = np.empty((height, width), dtype=np.uint16)
    raw[:, 0::2] = packed[:, :, 0] | ((packed[:, :, 1] & 15) << 8)
    raw[:, 1::2] = (packed[:, :, 1] >> 4) | (packed[:, :, 2] << 4)
    return data, header, raw, sequence, source


def decode_and_compare(stream, expected, seed, version=1):
    height, width = expected.shape
    table = prefix_table(version)
    bits = Bits(stream)
    vertical = [[seed, seed], [seed, seed]]
    for y in range(height):
        horizontal = [0, 0]
        for x in range(width):
            length, category = table[bits.peek(8)]
            if not length:
                raise ValueError(f'Invalid F0 prefix at sample {y * width + x}')
            bits.read(length)
            payload = bits.read(category)
            difference = payload
            if category and not (payload & (1 << (category - 1))):
                difference -= (1 << category) - 1
            predictor = vertical[y & 1][x] if x < 2 else horizontal[x & 1]
            value = predictor + difference
            if x < 2:
                vertical[y & 1][x] = value
            horizontal[x & 1] = value
            if value != int(expected[y, x]):
                raise ValueError(f'Sample mismatch at ({y},{x}): decoded {value}, expected {int(expected[y, x])}')
    trailing = len(stream) * 8 - bits.position
    if trailing < 0 or trailing > 7:
        raise ValueError(f'Unexpected trailing bit count: {trailing}')
    # Trailing bits are byte-alignment padding. The QEMU model writes zeros,
    # but the real RAW block may pad with ones, so their value is not checked.
    return bits.position, trailing


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--status', type=Path, required=True)
    parser.add_argument('--stream', type=Path, required=True)
    parser.add_argument('--z12', type=Path)
    parser.add_argument('--constant-sample', type=int,
                        help='verify a synthetic full frame whose every unpacked 12bit sample has this value')
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    if (args.z12 is None) == (args.constant_sample is None):
        parser.error('select exactly one input source: --z12 or --constant-sample')
    status_bytes = args.status.read_bytes()
    if len(status_bytes) != 128:
        raise ValueError('Expected a 128-byte C12S status file')
    status = struct.unpack('<32I', status_bytes)
    if status[0] != 0x43323152 or status[1] not in (1, 2, 3, 4) or status[30] != (~status[0] & 0xFFFFFFFF):
        raise ValueError('Invalid C12S header')
    stream = args.stream.read_bytes()
    crop_x = status[4] if status[1] >= 2 else 0
    crop_y = status[25] if status[1] >= 2 else 0
    if crop_x % 2 or crop_y % 2:
        raise ValueError('Invalid crop alignment')
    if args.constant_sample is not None:
        if not 0 <= args.constant_sample <= 4095:
            raise ValueError('Constant sample must fit in 12 bits')
        expected = np.full((status[6], status[5]), args.constant_sample, dtype=np.uint16)
        sequence = None
        source = status[12]
        source_width = status[5] + crop_x
        source_height = status[6] + crop_y
        source_frame_bytes = status[7] * status[6]
        source_sha256 = None
        input_description = f'synthetic constant 12bit sample {args.constant_sample}'
    else:
        z12, header, expected, sequence, source = read_z12(args.z12)
        if crop_x + status[5] > header[3] or crop_y + status[6] > header[4]:
            raise ValueError('Invalid crop geometry')
        expected = expected[crop_y:crop_y + status[6], crop_x:crop_x + status[5]].copy()
        if status[7] != header[6]:
            raise ValueError('C12S and Z12 source pitch differ')
        source_width = int(header[3])
        source_height = int(header[4])
        source_frame_bytes = int(header[7])
        source_sha256 = hashlib.sha256(z12).hexdigest()
        input_description = 'captured Z12 frame'
    if status[2]:
        raise ValueError(f'Compressor reported error {status[2]:#x}')
    if status[3] != 1:
        raise ValueError(f'Original wait returned {status[3]}')
    expected_capacity = status[8] * status[6]
    if status[9] != expected_capacity or not status[8]:
        raise ValueError('Invalid output capacity or pitch')
    if status[10] != len(stream):
        raise ValueError('Reported and actual compressed lengths differ')
    if not 0 < len(stream) <= status[9]:
        raise ValueError('Compressed length is zero or exceeds capacity')
    if status[19] != 0xA5C12A5A:
        raise ValueError('Output guard changed')
    position, trailing = decode_and_compare(stream, expected, status[11], status[1])
    ticks = status[17]
    report = {
        'result': 'pass',
        'width': status[5],
        'height': status[6],
        'source_width': source_width,
        'source_height': source_height,
        'bits': 12,
        'pitch': status[7],
        'input': input_description,
        'crop_x': crop_x,
        'crop_y': crop_y,
        'samples': int(expected.size),
        'sequence': sequence,
        'source_address': f'{source:#x}',
        'source_sha256': source_sha256,
        'compressed_sha256': hashlib.sha256(stream).hexdigest(),
        'compressed_bytes': len(stream),
        'source_frame_bytes': source_frame_bytes,
        'ratio_to_padded_source': len(stream) / source_frame_bytes,
        'ratio_to_ideal_packed12': len(stream) / (expected.size * 12 / 8),
        'capacity_bytes': status[9],
        'capacity_used': len(stream) / status[9],
        'ticks': ticks,
        'seconds_at_48mhz': ticks / 48_000_000,
        'equivalent_frames_per_second_at_48mhz': 48_000_000 / ticks if ticks else None,
        'consumed_bits': position,
        'padding_bits': trailing,
        'original_wait_result': status[3],
        'original_status': list(status[14:17]),
        'guard': f'{status[19]:#x}',
        'verification': 'independent scalar Nikon F0 decode, all samples identical'
    }
    text = json.dumps(report, indent=2) + '\n'
    if args.output:
        args.output.write_text(text, encoding='utf-8')
    print(text, end='')


if __name__ == '__main__':
    main()
