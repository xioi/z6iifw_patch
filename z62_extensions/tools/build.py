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
    parser.add_argument('--raw12', action='store_true',
                        help='QEMU-only prototype; known to crash a real camera during recording')
    parser.add_argument('--raw12-hook-only', action='store_true',
                        help='diagnose only the MIPU hook; no RAW reads, buffers, menus or files')
    parser.add_argument('--raw12-single-frame', action='store_true',
                        help='copy one frame to memory per recording; no files, menus or retries')
    parser.add_argument('--raw12-single-export', action='store_true',
                        help='export one captured frame only after normal recording has stopped')
    parser.add_argument('--raw12-dual-frame', action='store_true',
                        help='capture two consecutive frames in memory and export both after stopping')
    parser.add_argument('--raw12-rawout-single', action='store_true',
                        help='research one MIPU RAW-output DMA frame without a CPU frame copy')
    parser.add_argument('--raw12-dma-single', action='store_true',
                        help='research one frame split between XDMAC channel 3 and the CPU')
    parser.add_argument('--raw12-dma-dual', action='store_true',
                        help='capture two consecutive frames with XDMAC and export both after stopping')
    parser.add_argument('--raw12-dma-burst4', action='store_true',
                        help='capture four consecutive frames in memory and export after stopping')
    parser.add_argument('--raw12-dma-stream8', action='store_true',
                        help='research eight frames through a bounded ring and a writer task')
    parser.add_argument('--raw12-dma-stream16', action='store_true',
                        help='research sixteen ring-reused frames with refresh diagnostics')
    parser.add_argument('--raw12-compress-single', action='store_true',
                        help='capture one frame, then run the RAW block after recording stops')
    parser.add_argument('--raw12-compress-crop1080', action='store_true',
                        help='crop the compressor input to 1920x1080 with Bayer-aligned offsets')
    parser.add_argument('--raw12-compress-nef-buffer', action='store_true',
                        help='reuse the original NEF input/output buffers for one compression probe')
    parser.add_argument('--raw12-compress-nef-static', action='store_true',
                        help='use the captured original NEF preset as a fallback for the buffer probe')
    parser.add_argument('--raw12-compress-nef-selftest', action='store_true',
                        help='compress a synthetic native-geometry 12bit constant frame in the original NEF buffers')
    parser.add_argument('--raw12-compress-native', action='store_true',
                        help='submit the job through the stock firmware wrapper at 0x103b79e8 instead of direct register start')
    parser.add_argument('--raw12-compress-async', action='store_true',
                        help='post the job to the native NEF task queue at 0x103b7bc0 (Z7II-style async submit) instead of calling the wrapper inline')
    parser.add_argument('--raw12-video', action='store_true',
                        help='continuous RAW video: per-frame async NEF encode into a ZRV stream (bring-up MVP)')
    parser.add_argument('--raw12-video-write-chunk', type=int, choices=(1048576, 2097152), default=2097152,
                        help='maximum bytes per RAW-video file write call (default: 2097152)')
    parser.add_argument('--raw12-video-mxic-test', action='store_true',
                        help='record MXIC snapshots with each RAW-video card-write timing')
    parser.add_argument('--raw12-video-hplus-table', action='store_true',
                        help='read-only snapshot of candidate H+ mode-table index 1 and its pointed config block; does not apply MXIC settings')
    parser.add_argument('--raw12-video-zrv13', action='store_true',
                        help='write the Z7II-style aligned ZRV stream with Z62 metadata')
    parser.add_argument('--raw12-video-audio', action='store_true',
                        help='capture native stereo PCM into the ZRV13 stream')
    parser.add_argument('--raw12-video-source-trace', action='store_true',
                        help='export a separate RAW source timing and sample trace after recording')
    parser.add_argument('--raw12-video-write-bench', action='store_true',
                        help='after closing each ZRV, benchmark 256 KiB and 2 MiB card writes and store results only in RST')
    parser.add_argument('--raw12-video-queue-trace', action='store_true',
                        help='record ready/writing slot counts immediately before and after every ZRV frame write')
    parser.add_argument('--raw12-video-stable-phase', action='store_true',
                        help='test the observed stable MIPU phase in 1080p29.97')
    parser.add_argument('--raw12-video-preview-ring', action='store_true',
                        help='test previous-slot capture in FHD and UHD movie modes through 60p')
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
    parser.add_argument('--no-loaded-indicator', action='store_true',
                        help='disable the persistent Custom FW loaded menu item')
    parser.add_argument('--force', action='store_true',
                        help='replace the previous module and configuration manifest')
    args = parser.parse_args()

    if not (args.portrait or args.evf or args.movie or args.video_rotation or args.raw12 or
            args.raw12_hook_only or args.raw12_single_frame or args.raw12_single_export or args.raw12_dual_frame or
            args.raw12_rawout_single or args.raw12_dma_single or args.raw12_dma_dual or args.raw12_dma_burst4 or args.raw12_dma_stream8 or args.raw12_dma_stream16 or args.raw12_compress_single or args.raw12_compress_nef_buffer or args.raw12_compress_nef_static or args.nef_dump or args.write_bench or args.focus_probe or args.raw12_video):
        parser.error('select at least one feature, including the explicitly selected RAW12 research modes')
    if (args.raw12+args.raw12_hook_only+args.raw12_single_frame+args.raw12_single_export+args.raw12_dual_frame+
        args.raw12_rawout_single+args.raw12_dma_single+args.raw12_dma_dual+args.raw12_dma_burst4+args.raw12_dma_stream8+args.raw12_dma_stream16+args.raw12_compress_single+args.nef_dump+args.write_bench+args.raw12_video)>1:
        parser.error('the RAW12 research modes are mutually exclusive')
    if args.write_bench_volume != 'auto' and not args.write_bench:
        parser.error('--write-bench-volume requires --write-bench')
    if args.raw12_video_write_chunk != 2097152 and not args.raw12_video:
        parser.error('--raw12-video-write-chunk requires --raw12-video')
    if args.raw12_video_zrv13 and not args.raw12_video:
        parser.error('--raw12-video-zrv13 requires --raw12-video')
    if args.raw12_video_mxic_test and (not args.raw12_video or not args.raw12_video_zrv13):
        parser.error('--raw12-video-mxic-test requires video and ZRV13')
    if args.raw12_video_hplus_table and (not args.raw12_video or not args.raw12_video_mxic_test):
        parser.error('--raw12-video-hplus-table requires video and MXIC diagnostics')
    if args.raw12_video_audio and not args.raw12_video_source_trace:
        parser.error('--raw12-video-audio requires --raw12-video-source-trace')
    if args.raw12_video_source_trace and not args.raw12_video_zrv13:
        parser.error('--raw12-video-source-trace requires --raw12-video-zrv13')
    if args.raw12_video_write_bench and not args.raw12_video_source_trace:
        parser.error('--raw12-video-write-bench requires --raw12-video-source-trace')
    if args.raw12_video_queue_trace and not args.raw12_video_source_trace:
        parser.error('--raw12-video-queue-trace requires --raw12-video-source-trace')
    if args.raw12_video_stable_phase and not args.raw12_video_source_trace:
        parser.error('--raw12-video-stable-phase requires --raw12-video-source-trace')
    if args.raw12_video_preview_ring and (not args.raw12_video_source_trace or args.raw12_video_stable_phase):
        parser.error('--raw12-video-preview-ring requires source trace and excludes stable-phase capture')
    if args.raw12_compress_crop1080 and not args.raw12_compress_single:
        parser.error('--raw12-compress-crop1080 requires --raw12-compress-single')
    if args.raw12_compress_nef_buffer and not args.raw12_compress_single:
        parser.error('--raw12-compress-nef-buffer requires --raw12-compress-single')
    if args.raw12_compress_nef_static and not args.raw12_compress_nef_buffer:
        parser.error('--raw12-compress-nef-static requires --raw12-compress-nef-buffer')
    if args.raw12_compress_nef_selftest and not args.raw12_compress_nef_buffer:
        parser.error('--raw12-compress-nef-selftest requires --raw12-compress-nef-buffer')
    if args.raw12_compress_nef_selftest and args.raw12_compress_crop1080:
        parser.error('--raw12-compress-nef-selftest cannot be combined with --raw12-compress-crop1080')
    if args.raw12_compress_native and not args.raw12_compress_single:
        parser.error('--raw12-compress-native requires --raw12-compress-single')
    if args.raw12_compress_async and not args.raw12_compress_native:
        parser.error('--raw12-compress-async requires --raw12-compress-native')

    portrait = args.portrait or args.evf or args.focus_probe
    configuration = dict(portrait=portrait, evf=args.evf, movie=args.movie,
                         video_rotation=args.video_rotation, raw12=args.raw12,
                         raw12_hook_only=args.raw12_hook_only, raw12_single_frame=args.raw12_single_frame,
                         raw12_single_export=args.raw12_single_export, raw12_dual_frame=args.raw12_dual_frame,
                         raw12_rawout_single=args.raw12_rawout_single, raw12_dma_single=args.raw12_dma_single,
                         raw12_dma_dual=args.raw12_dma_dual, raw12_dma_burst4=args.raw12_dma_burst4,
                         raw12_dma_stream8=args.raw12_dma_stream8, raw12_dma_stream16=args.raw12_dma_stream16,
                         raw12_compress_single=args.raw12_compress_single,
                         raw12_compress_crop1080=args.raw12_compress_crop1080,
                         raw12_compress_nef_buffer=args.raw12_compress_nef_buffer,
                         raw12_compress_nef_static=args.raw12_compress_nef_static,
                         raw12_compress_nef_selftest=args.raw12_compress_nef_selftest,
                         raw12_video=args.raw12_video,
                         raw12_video_zrv13=args.raw12_video_zrv13,
                         raw12_video_audio=args.raw12_video_audio,
                         raw12_video_source_trace=args.raw12_video_source_trace,
                         raw12_video_write_bench=args.raw12_video_write_bench,
                         raw12_video_queue_trace=args.raw12_video_queue_trace,
                         raw12_video_stable_phase=args.raw12_video_stable_phase,
                         raw12_video_preview_ring=args.raw12_video_preview_ring,
                         raw12_video_write_chunk=args.raw12_video_write_chunk,
                         raw12_video_mxic_test=args.raw12_video_mxic_test,
                         raw12_video_hplus_table=args.raw12_video_hplus_table,
                         nef_dump=args.nef_dump,
                         write_bench=args.write_bench, write_bench_volume=args.write_bench_volume,
                         focus_probe=args.focus_probe, histogram=False,
                         loaded_indicator=not args.no_loaded_indicator)
    raw12_hook = args.raw12_hook_only or args.raw12_single_frame or args.raw12_single_export or args.raw12_dual_frame or args.raw12_rawout_single or args.raw12_dma_single or args.raw12_dma_dual or args.raw12_dma_burst4 or args.raw12_dma_stream8 or args.raw12_dma_stream16 or args.raw12_compress_single or args.nef_dump or args.write_bench or args.raw12_video
    raw12_frame = args.raw12_single_frame or args.raw12_single_export or args.raw12_dual_frame or args.raw12_rawout_single or args.raw12_dma_single or args.raw12_dma_dual or args.raw12_dma_burst4 or args.raw12_dma_stream8 or args.raw12_dma_stream16 or args.raw12_compress_single or args.nef_dump or args.write_bench or args.raw12_video
    raw12_export = args.raw12_single_export or args.raw12_dual_frame or args.raw12_rawout_single or args.raw12_dma_single or args.raw12_dma_dual or args.raw12_dma_burst4 or args.raw12_dma_stream8 or args.raw12_dma_stream16 or args.raw12_compress_single or args.nef_dump or args.write_bench or args.raw12_video
    defines = [f'Z62_WITH_PORTRAIT={int(portrait)}',
               f'Z62_WITH_LOADED_INDICATOR={int(not args.no_loaded_indicator)}',
               f'Z62_WITH_MOVIE={int(args.movie)}',
               f'Z62_WITH_MOVIE_ROTATION={int(args.video_rotation)}',
               f'Z62_WITH_RAW12={int(args.raw12)}',
               f'Z62_WITH_RAW12_HOOK_ONLY={int(raw12_hook)}',
               f'Z62_RAW12_SINGLE_FRAME={int(raw12_frame)}',
               f'Z62_RAW12_SINGLE_EXPORT={int(raw12_export)}',
               f'Z62_RAW12_DUAL_FRAME={int(args.raw12_dual_frame)}',
               f'Z62_RAW12_RAWOUT_SINGLE={int(args.raw12_rawout_single)}',
               f'Z62_RAW12_DMA_SINGLE={int(args.raw12_dma_single)}',
               f'Z62_RAW12_DMA_DUAL={int(args.raw12_dma_dual)}',
               f'Z62_RAW12_DMA_BURST4={int(args.raw12_dma_burst4)}',
               f'Z62_RAW12_DMA_STREAM8={int(args.raw12_dma_stream8)}',
               f'Z62_RAW12_DMA_STREAM16={int(args.raw12_dma_stream16)}',
               f'Z62_RAW12_COMPRESS_SINGLE={int(args.raw12_compress_single)}',
               f'Z62_RAW12_COMPRESS_CROP1080={int(args.raw12_compress_crop1080)}',
               f'Z62_RAW12_COMPRESS_NEF_BUFFER={int(args.raw12_compress_nef_buffer)}',
               f'Z62_RAW12_COMPRESS_NEF_STATIC={int(args.raw12_compress_nef_static)}',
               f'Z62_RAW12_COMPRESS_NEF_SELFTEST={int(args.raw12_compress_nef_selftest)}',
               f'Z62_RAW12_COMPRESS_NATIVE={int(args.raw12_compress_native)}',
               f'Z62_RAW12_COMPRESS_ASYNC={int(args.raw12_compress_async)}',
               f'Z62_RAW12_VIDEO={int(args.raw12_video)}',
               f'Z62_RAW12_VIDEO_ZRV13={int(args.raw12_video_zrv13)}',
               f'Z62_RAW12_VIDEO_AUDIO={int(args.raw12_video_audio)}',
               f'Z62_RAW12_VIDEO_SOURCE_TRACE={int(args.raw12_video_source_trace)}',
               f'Z62_RAW12_VIDEO_WRITE_BENCH={int(args.raw12_video_write_bench)}',
               f'Z62_RAW12_VIDEO_QUEUE_TRACE={int(args.raw12_video_queue_trace)}',
               f'Z62_RAW12_VIDEO_STABLE_PHASE={int(args.raw12_video_stable_phase)}',
               f'Z62_RAW12_VIDEO_PREVIEW_RING={int(args.raw12_video_preview_ring)}',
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
    if args.raw12:
        report.update(camera_failed=True,
                      camera_failure='Real Z6II 1080p30: recording freeze, display corruption and watchdog reboot; no MOV/Z12 produced')
    manifest.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(output=str(args.output), configuration=configuration,
                          module_bytes=len(image), module_sha256=digest,
                          manifest=str(manifest)), indent=2))


if __name__ == '__main__':
    main()
