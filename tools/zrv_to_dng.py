#!/usr/bin/env python3
"""Convert a ZRV raw-video stream to a sequence of uncompressed DNG files.

ZRV layout (mirrors the z7ii movie_raw container):
  64-byte file header (16 LE u32):
    [0] magic 0x3153525a 'ZRV1'  [1] format version  [2] target  [3] 64
    [4] source width  [5] source height  [6] source stride  [7] code bits
    [8] fps numerator  [9] frame step  [10] cfa  [11] frame width
    [12] frame height  [13] crop x  [14] crop y  [15] frame limit
  per frame, 64-byte packet header (16 LE u32) then payload:
    [0] magic 0x3152465a 'ZFR1'  [1] 64  [2] payload_bytes  [3] ordinal
    [4] address  [5] start_tick  [6] copy_ms  [7] tail_token  [8..15] reserved
  payload is one NEF lossless-compressed RAW12 frame (seed 512).
  The stream ends with a 0x444e455a 'ZEND' footer.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path

import numpy as np

from nef_to_dng import decode_nef
from z12_to_dng import write_dng

ZRV_MAGIC = 0x3153525A
ZRV_FRAME_MAGIC = 0x3152465A
ZRV_END_MAGIC = 0x444E455A
ZRV_DIAG_MAGIC = 0x31474452
DEFAULT_COLOR_PROFILE = Path(__file__).with_name('z62_canoe_color_profile.json')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input', type=Path)
    parser.add_argument('--output', type=Path, required=True, help='output DNG path or prefix')
    parser.add_argument('--color-profile', type=Path, default=DEFAULT_COLOR_PROFILE,
                        help=f'DNG color profile JSON (default: {DEFAULT_COLOR_PROFILE.name})')
    parser.add_argument('--black-level', type=int)
    parser.add_argument('--limit', type=int, default=0, help='max frames to convert (0 = all)')
    parser.add_argument('--force', action='store_true')
    args = parser.parse_args()

    data = args.input.read_bytes()
    if len(data) < 64:
        raise ValueError('ZRV too short')
    header = struct.unpack_from('<16I', data, 0)
    if header[0] != ZRV_MAGIC or header[3] != 64:
        raise ValueError('Invalid ZRV header')
    src_w, src_h, src_stride, code_bits = header[4:8]
    fps_num, frame_step, cfa = header[8:11]
    width, height, crop_x, crop_y, frame_limit = header[11:16]
    if code_bits != 12 or width % 2 or height % 2:
        raise ValueError('Unsupported ZRV geometry')

    profile = json.loads(args.color_profile.read_text(encoding='utf-8')) if args.color_profile else None
    offset = 64
    outputs = []
    ordinals = []
    index = 0
    while offset + 64 <= len(data):
        magic, header_bytes, payload_bytes, ordinal = struct.unpack_from('<4I', data, offset)
        if magic == ZRV_END_MAGIC:
            break
        if magic == ZRV_DIAG_MAGIC:
            if offset + 128 > len(data):
                raise ValueError(f'Truncated diagnostic block at offset {offset}')
            version = struct.unpack_from('<I', data, offset + 4)[0]
            if version not in (1, 2):
                raise ValueError(f'Unsupported diagnostic version {version} at offset {offset}')
            if version == 2 and offset + 256 <= len(data) and struct.unpack_from('<I', data, offset + 128)[0] == 0x32544752:
                trace = struct.unpack_from('<32I', data, offset + 128)
                print(json.dumps({'write_trace_format': 'RGT2', 'write_trace_version': trace[1],
                                  'write_trace_count': trace[2], 'write_trace_next': trace[3],
                                  'recent_writes': [list(trace[4+i*4:8+i*4]) for i in range(6)]}, indent=2))
                offset += 256
            elif version == 2 and offset + 384 <= len(data) and struct.unpack_from('<I', data, offset + 128)[0] == 0x33544752:
                trace = struct.unpack_from('<64I', data, offset + 128)
                count = min(trace[2], 8)
                entries = [list(trace[4+i*7:11+i*7]) for i in range(count)]
                for entry in entries:
                    entry[0] = {1: 'file_header', 2: 'frame_packet', 3: 'frame_payload',
                                 4: 'file_footer_and_diagnostics'}.get(entry[0], 'other')
                print(json.dumps({'write_trace_format': 'RGT3', 'write_trace_version': trace[1],
                                  'write_trace_count': count, 'write_trace_next': trace[3],
                                  'recent_writes': entries,
                                  'fields': ['stage', 'frame_ordinal', 'slot', 'requested_bytes',
                                             'elapsed_ticks', 'result', 'actual_bytes']}, indent=2))
                offset += 384
            elif version == 2 and offset + 768 <= len(data) and struct.unpack_from('<I', data, offset + 128)[0] == 0x34544752:
                trace = struct.unpack_from('<160I', data, offset + 128)
                count = min(trace[2], 12)
                entries = [list(trace[4+i*9:13+i*9]) for i in range(count)]
                for entry in entries:
                    entry[0] = {1: 'file_header', 2: 'frame_packet', 3: 'frame_payload',
                                 4: 'file_footer_and_diagnostics'}.get(entry[0], 'other')
                stages = [list(trace[144+i*8:152+i*8]) for i in range(5)]
                print(json.dumps({'write_trace_format': 'RGT4', 'write_trace_version': trace[1],
                                  'write_trace_count': count, 'write_trace_next': trace[3],
                                  'recent_writes': entries,
                                  'fields': ['stage', 'frame_ordinal', 'slot', 'file_offset',
                                             'requested_bytes', 'cache_clean_ticks',
                                             'write_ticks', 'result', 'actual_bytes'],
                                  'stage_stats': stages,
                                  'stage_stats_fields': ['calls', 'actual_bytes',
                                                         'clean_total_ticks', 'clean_max_ticks',
                                                         'write_total_ticks', 'write_max_ticks',
                                                         'failures', 'last_end_offset']}, indent=2))
                offset += 896
            else:
                offset += 128
            continue
        if magic != ZRV_FRAME_MAGIC or header_bytes != 64:
            raise ValueError(f'Invalid frame record at offset {offset}')
        payload = data[offset + 64:offset + 64 + payload_bytes]
        if len(payload) != payload_bytes:
            raise ValueError(f'Truncated frame {ordinal}')
        raw = decode_nef(payload, width, height, 512, 4)
        path = args.output.with_name(f'{args.output.stem}-{ordinal:04d}{args.output.suffix}')
        write_dng(path, raw, args.force, profile, args.black_level)
        outputs.append(path)
        ordinals.append(ordinal)
        offset += 64 + payload_bytes
        index += 1
        if args.limit and index >= args.limit:
            break

    report = {
        'input': str(args.input), 'input_sha256': hashlib.sha256(data).hexdigest(),
        'source': [src_w, src_h, src_stride], 'code_bits': code_bits,
        'frame': [width, height], 'crop': [crop_x, crop_y], 'fps_numerator': fps_num,
        'frame_step': frame_step, 'cfa': 'RGGB', 'dng_bits': 16,
        'frames': len(outputs), 'ordinals': ordinals,
        'color_matrix': profile.get('name', 'custom') if profile else 'identity (not calibrated)',
        'color_profile': str(args.color_profile) if args.color_profile else None,
        'color_profile_sha256': hashlib.sha256(args.color_profile.read_bytes()).hexdigest() if args.color_profile else None,
        'black_level': args.black_level if args.black_level is not None else profile.get('black_level') if profile else None,
        'as_shot_neutral': profile.get('as_shot_neutral') if profile else None,
        'outputs': [str(p) for p in outputs],
        'output_sha256': [hashlib.sha256(p.read_bytes()).hexdigest() for p in outputs],
    }
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
