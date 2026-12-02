Z62 RAW video post-record card write benchmark

Build: Z6II C 1.70 module; ZRV remains v13. Build configuration uses --raw12-video --raw12-video-zrv13 --raw12-video-source-trace --raw12-video-write-bench.

Behavior:
- Each recording is written and closed as usual. Only after normal recording has stopped, the module releases its large capture/output buffers and runs two sequential card-write tests on the same logical volume as the clip.
- Each test writes 32 MiB of deterministic non-image data to a new, unique Z62Bxxx.BIN file. Test 1 uses 256 KiB writes; test 2 uses 2 MiB writes. Cache clean is measured separately in 256 KiB chunks.
- The module does not overwrite existing files and does not delete the benchmark files. Ensure at least 64 MiB plus filesystem overhead is free on the target card. The tests run after capture specifically so they cannot throttle or alter the clip being measured.
- Benchmark metrics are appended only to the paired RST as a WBEN trailer (RST version 7). No benchmark records are added to the ZRV. The RST also keeps its existing source/pipeline trace.
- Each RST result records target, actual bytes written, chunk size, clean/write call counts, clean/write/data/open/close ticks, result codes, and unique file index. A failed or incomplete case is still represented in the WBEN records.

Test:
1. Back up cards first, install this Z62APP.BIN on the card used to load modules, and use the camera's normal RAW-video workflow.
2. Record a short clip, stop normally, then wait for the camera to finish the post-stop card test and RST write. Do not remove either card while activity is ongoing.
3. Retrieve the paired Z62Vxxx.RST and Z62Vxxx.ZRV. The two Z62Bxxx.BIN files are test payloads and may be deleted later by the user from a computer after confirming the benchmark completed.
4. Parse the RST: python3 tools/analyze_zrv_source.py Z62Vxxx.RST

This is a first diagnostic build, not a validated speed improvement or a safety certification. It measures camera-side API timing under this card, slot, filesystem, and occupancy state. The 256 KiB and 2 MiB runs are sequential; compare repeated runs and retain the RSTs. The two cases also create filesystem metadata and may measure different card states as the card fills.

Artifact SHA-256: f1a6a6992ac24f4e63d90784d62ee2b49142c9f46b353983801e0ae0a7f94220
Artifact size: 11,904 bytes (11,648-byte image plus 256-byte alignment padding)
