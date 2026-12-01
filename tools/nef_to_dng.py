#!/usr/bin/env python3
"""Convert a NEF lossless-compressed RAW12 frame (RAWC) to an uncompressed DNG.

The frame geometry and predictor seed come from the matching C12S status file.
Uses the independent scalar Nikon F0 decoder (no camera/QEMU code), then writes
an uncompressed 16-bit Bayer DNG via the shared z12_to_dng writer.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path

import numpy as np

from verify_raw_compress import prefix_table, Bits
from z12_to_dng import write_dng


def decode_nef(stream, width, height, seed, version):
    table = prefix_table(version)
    bits = Bits(stream)
    vertical = [[seed, seed], [seed, seed]]
    raw = np.empty((height, width), dtype=np.uint16)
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
            raw[y, x] = value
    return raw


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stream', type=Path, required=True, help='RAWC compressed frame')
    parser.add_argument('--status', type=Path, required=True, help='matching C12S status file')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--color-profile', type=Path, help='JSON with DNG matrix, black level and AsShotNeutral')
    parser.add_argument('--black-level', type=int)
    parser.add_argument('--force', action='store_true')
    args = parser.parse_args()

    status_bytes = args.status.read_bytes()
    if len(status_bytes) != 128:
        raise ValueError('Expected a 128-byte C12S status file')
    status = struct.unpack('<32I', status_bytes)
    if status[0] != 0x43323152 or status[1] not in (1, 2, 3, 4) or status[30] != (~status[0] & 0xFFFFFFFF):
        raise ValueError('Invalid C12S header')
    width, height, seed, version = status[5], status[6], status[11], status[1]
    length = status[10]
    stream = args.stream.read_bytes()
    if length > len(stream):
        raise ValueError('C12S length exceeds stream size')
    stream = stream[:length]

    raw = decode_nef(stream, width, height, seed, version)
    profile = json.loads(args.color_profile.read_text(encoding='utf-8')) if args.color_profile else None
    write_dng(args.output, raw, args.force, profile, args.black_level)

    report = {
        'stream': str(args.stream), 'stream_sha256': hashlib.sha256(stream).hexdigest(),
        'width': width, 'height': height, 'seed': seed, 'version': version,
        'compressed_bytes': length, 'samples': width * height,
        'ratio_to_ideal_packed12': length / (width * height * 12 / 8),
        'cfa': 'RGGB', 'dng_bits': 16,
        'color_matrix': profile.get('name', 'custom') if profile else 'identity (not calibrated)',
        'output': str(args.output), 'output_sha256': hashlib.sha256(args.output.read_bytes()).hexdigest(),
    }
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
