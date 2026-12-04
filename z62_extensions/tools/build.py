#!/usr/bin/env python3
"""Build one Z6II SD module with a selectable feature configuration."""
import argparse
import hashlib
import json
from pathlib import Path

from module import build as build_native

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'plugins/extensions.c'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--portrait', action='store_true',
                        help='rotate the LCD shooting and supported menu UI')
    parser.add_argument('--evf', action='store_true',
                        help='enable the experimental EVF portrait path; implies --portrait')
    parser.add_argument('--movie', action='store_true',
                        help='enable the experimental normal-movie duration extension')
    parser.add_argument('--video-rotation', action='store_true',
                        help='write the latched camera orientation into MOV/MP4 track metadata')
    parser.add_argument('--raw12-video', action='store_true',
                        help='continuous RAW video: async NEF encode to ZRV v13 with audio and four-slot preview capture')
    parser.add_argument('--raw12-video-write-chunk', type=int, choices=(1048576, 2097152), default=2097152,
                        help='maximum bytes per RAW-video file write call (default: 2097152)')
    parser.add_argument('--raw12-video-mxic-test', action='store_true',
                        help='record MXIC snapshots with each RAW-video card-write timing')
    parser.add_argument('--raw12-video-hplus-table', action='store_true',
                        help='read-only snapshot of candidate H+ mode-table index 1 and its pointed config block; does not apply MXIC settings')
    parser.add_argument('--raw12-video-source-trace', action='store_true',
                        help='write the in-memory RAW source timing and sample trace to a separate RST file')
    parser.add_argument('--raw12-video-write-bench', action='store_true',
                        help='after closing each ZRV, benchmark 256 KiB and 2 MiB card writes and store results only in RST')
    parser.add_argument('--raw12-video-queue-trace', action='store_true',
                        help='record ready/writing slot counts immediately before and after every ZRV frame write')
    parser.add_argument('--nef-dump', action='store_true',
                        help='dump the original NEF job presets and codec tables after a still capture')
    parser.add_argument('--write-bench', action='store_true',
                        help='compare 256 KiB, 1 MiB and 4 MiB writes with volume and cache timing; no RAW capture')
    parser.add_argument('--write-bench-volume', choices=('auto', 'A', 'B'), default='auto',
                        help='restrict write-bench output to a volume (default: try B then A)')
    parser.add_argument('--focus-probe', action='store_true',
                        help='enable focus diagnostics; implies --portrait')
    parser.add_argument('--output', type=Path, default=Path('artifacts/Z62APP.BIN'),
                        help='module output path (default: %(default)s)')
    parser.add_argument('--menu-page-diag', action='store_true',
                        help='read-only sample the Z6II setup page-index table and write MPD RST')
    parser.add_argument('--menu-snapshot-diag', action='store_true',
                        help='read-only sample fixed setup objects and candidate menu global to MSD RST')
    parser.add_argument('--menu-sdk-test', action='store_true',
                        help='install a native SDK ON/OFF page test without touching RAW configuration')
    parser.add_argument('--raw-menu-test', action='store_true',
                        help='test the RAW configuration menu without installing RAW capture hooks')
    parser.add_argument('--no-module-config', action='store_true',
                        help='disable the shared module-config menu service (the config API remains available)')
    parser.add_argument('--no-loaded-indicator', action='store_true',
                        help='disable the persistent hacked by imjiong setup-menu row')
    parser.add_argument('--force', action='store_true',
                        help='replace the previous module and configuration manifest')
    args = parser.parse_args()

    if not (args.portrait or args.evf or args.movie or args.video_rotation or args.nef_dump or args.write_bench or args.focus_probe or args.raw12_video or args.raw_menu_test or args.menu_page_diag or args.menu_snapshot_diag or args.menu_sdk_test or not args.no_module_config):
        parser.error('select at least one feature')
    if (args.nef_dump+args.write_bench+args.raw12_video+args.menu_page_diag+args.menu_snapshot_diag)>1:
        parser.error('RAW12 video, NEF dump, write-bench and menu diagnostics are mutually exclusive')
    if (args.menu_page_diag or args.menu_snapshot_diag or args.menu_sdk_test) and (args.portrait or args.evf or args.movie or args.video_rotation or args.focus_probe):
        parser.error('menu diagnostics must be built without UI, movie or focus hooks')
    if (args.menu_snapshot_diag or args.menu_sdk_test) and not args.no_module_config:
        parser.error('standalone menu tests require --no-module-config')
    if args.menu_sdk_test and (args.raw12_video or args.nef_dump or args.write_bench or args.menu_page_diag or args.menu_snapshot_diag):
        parser.error('--menu-sdk-test is a standalone menu test')
    if args.raw_menu_test and (args.raw12_video or args.nef_dump or args.write_bench or args.menu_page_diag or args.menu_snapshot_diag or args.menu_sdk_test):
        parser.error('--raw-menu-test is a standalone menu test')
    if args.write_bench_volume != 'auto' and not args.write_bench:
        parser.error('--write-bench-volume requires --write-bench')
    if args.raw12_video_write_chunk != 2097152 and not args.raw12_video:
        parser.error('--raw12-video-write-chunk requires --raw12-video')
    if args.raw12_video_mxic_test and not args.raw12_video:
        parser.error('--raw12-video-mxic-test requires --raw12-video')
    if args.raw12_video_hplus_table and (not args.raw12_video or not args.raw12_video_mxic_test):
        parser.error('--raw12-video-hplus-table requires video and MXIC diagnostics')
    if (args.raw12_video_write_bench or args.raw12_video_queue_trace) and not args.raw12_video_source_trace:
        parser.error('RST diagnostics require --raw12-video-source-trace')

    portrait = args.portrait or args.evf or args.focus_probe
    configuration = dict(portrait=portrait, evf=args.evf, movie=args.movie,
                         video_rotation=args.video_rotation,
                         raw12_video=args.raw12_video, raw_menu_test=args.raw_menu_test,
                         raw12_video_source_trace=args.raw12_video_source_trace,
                         raw12_video_write_bench=args.raw12_video_write_bench,
                         raw12_video_queue_trace=args.raw12_video_queue_trace,
                         raw12_video_zrv13=args.raw12_video,
                         raw12_video_audio=args.raw12_video,
                         raw12_video_preview_ring=args.raw12_video,
                         raw12_video_write_chunk=args.raw12_video_write_chunk,
                         raw12_video_mxic_test=args.raw12_video_mxic_test,
                         raw12_video_hplus_table=args.raw12_video_hplus_table,
                         nef_dump=args.nef_dump,
                         write_bench=args.write_bench, write_bench_volume=args.write_bench_volume,
                         focus_probe=args.focus_probe, menu_page_diag=args.menu_page_diag,
                         menu_snapshot_diag=args.menu_snapshot_diag,
                         menu_sdk_test=args.menu_sdk_test, histogram=False,
                         module_config=not args.no_module_config,
                         loaded_indicator=not args.no_loaded_indicator and not args.no_module_config)
    raw12_hook = args.nef_dump or args.write_bench or args.raw12_video
    raw12_export = args.nef_dump or args.write_bench
    defines = [f'Z62_WITH_PORTRAIT={int(portrait)}',
               f'Z62_WITH_LOADED_INDICATOR={int(not args.no_loaded_indicator and not args.no_module_config)}',
               f'Z62_WITH_MODULE_CONFIG={int(not args.no_module_config)}',
               f'Z62_MENU_PAGE_DIAG={int(args.menu_page_diag)}',
               f'Z62_MENU_SNAPSHOT_DIAG={int(args.menu_snapshot_diag)}',
               f'Z62_MENU_SDK_TEST={int(args.menu_sdk_test)}',
               f'Z62_RAW12_MENU_TEST={int(args.raw_menu_test)}',
               f'Z62_WITH_MOVIE={int(args.movie)}',
               f'Z62_WITH_MOVIE_ROTATION={int(args.video_rotation)}',
               f'Z62_WITH_RAW12_HOOK_ONLY={int(raw12_hook)}',
               f'Z62_RAW12_SINGLE_EXPORT={int(raw12_export)}',
               f'Z62_RAW12_VIDEO={int(args.raw12_video or args.raw_menu_test)}',
               f'Z62_RAW12_VIDEO_ZRV13={int(args.raw12_video)}',
               f'Z62_RAW12_VIDEO_AUDIO={int(args.raw12_video)}',
               'Z62_RAW12_VIDEO_SOURCE_TRACE=1',
               f'Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT={int(args.raw12_video_source_trace)}',
               f'Z62_RAW12_VIDEO_WRITE_BENCH={int(args.raw12_video_write_bench)}',
               f'Z62_RAW12_VIDEO_QUEUE_TRACE={int(args.raw12_video_queue_trace)}',
               'Z62_RAW12_VIDEO_STABLE_PHASE=0',
               f'Z62_RAW12_VIDEO_PREVIEW_RING={int(args.raw12_video)}',
               f'Z62_RAW12_VIDEO_WRITE_CHUNK={args.raw12_video_write_chunk}',
               f'Z62_RAW12_VIDEO_MXIC_TEST={int(args.raw12_video_mxic_test)}',
               f'Z62_RAW12_VIDEO_HPLUS_TABLE={int(args.raw12_video_hplus_table)}',
               f'Z62_NEF_DUMP={int(args.nef_dump)}',
               f'Z62_RAW12_WRITE_BENCH={int(args.write_bench)}',
               f'Z62_RAW12_BENCH_VOLUME={ord(args.write_bench_volume) if args.write_bench_volume != "auto" else 0}',
               f'Z62_EVF_PORTRAIT={int(args.evf)}']
    if args.focus_probe:
        defines.append('Z62_FOCUS_PROBE=1')

    manifest = args.output.with_suffix(args.output.suffix + '.json')
    if not args.force and (args.output.exists() or manifest.exists()):
        parser.error('output or manifest already exists; use --force to replace them')

    image, report = build_native(SOURCE, defines)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(image)
    digest = hashlib.sha256(image).hexdigest()
    report.update(source='plugins/extensions.c', configuration=configuration,
                  defines=defines, module_bytes=len(image), module_sha256=digest,
                  camera_verified=False)
    if args.menu_page_diag:
        report['diagnostic'] = {
            'file': 'MPDxxx.RST',
            'rst_bytes': 64 + 60 * 32,
            'table_address': '0xC2033520',
            'values_per_sample': 8,
            'samples': 60,
            'writes_menu_memory': False,
            'calls_page_navigation': False,
        }
    if args.menu_snapshot_diag:
        report['diagnostic'] = {
            'file': 'MSDxxx.RST', 'rst_bytes': 64 + 60 * 92,
            'samples': 60, 'sample_interval_ms': 1000,
            'fixed_addresses': ['0xC181C598', '0xB2BBC6C8', '0xC1853E24', '0xC2033520'],
            'dereferences_runtime_pointers': False,
            'writes_menu_memory': False, 'calls_page_navigation': False,
        }
    manifest.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(output=str(args.output), configuration=configuration,
                          module_bytes=len(image), module_sha256=digest,
                          manifest=str(manifest)), indent=2))


if __name__ == '__main__':
    main()
