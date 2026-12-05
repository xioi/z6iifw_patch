[中文](README.md) | **English**

# ZRV Converter

A Rust implementation of ZRV v13 to DNG conversion, with a reusable `zrv_converter` library and two executables:

- `zrv-converter`: command-line converter.
- `zrv-converter-gui`: egui/eframe desktop interface with native file dialogs and progress reporting. Requires the `gui` feature.

The library parses Nikon Z 6II C 1.70 ZRV v13 containers, decodes Nikon F0 lossless RAW frames, writes uncompressed 16-bit Bayer DNGs, maps recorded white-balance gains to `AsShotNeutral`, and exports embedded stereo PCM to WAV. 10-bit DNGs use `WhiteLevel=1023`; 12-bit DNGs use the profile's white level. The default profile is embedded from `README.profile.json`, matching `tools/z62_liveview_color_profile.json` in the repository.

## Build

Use Rust 1.85 or newer; GUI dependencies include packages using edition 2024. CI uses the current stable toolchain.

Run in `zrv_converter`:

```sh
# CLI
cargo build --release --bin zrv-converter

# GUI
cargo build --release --features gui --bin zrv-converter-gui
```

Executables are created at:

```text
target/release/zrv-converter
target/release/zrv-converter-gui
```

Windows executables have an `.exe` suffix. On macOS, launch the GUI with:

```sh
./target/release/zrv-converter-gui
```

The GUI selects input ZRV, DNG prefix, optional WAV output and color profile, dropped-frame handling, frame limit, and overwrite permission. Conversion runs in a background thread with progress displayed. Current UI labels are Chinese.

## GitHub builds and releases

`.github/workflows/zrv-converter.yml` runs **manually only**. In GitHub Actions, select “Build and release ZRV Converter” → “Run workflow” and enter an existing pushed tag in `release_tag`, such as `v0.4.3`. The workflow checks out that tag and tests/builds CLI and GUI on native Windows x86_64, macOS Intel x86_64, and macOS Apple Silicon arm64 runners. Once all builds succeed, it creates or updates the tag's GitHub Release. Pushes, tags, and pull requests do not trigger it automatically.

Archives are named `zrv-converter-windows-x86_64.zip`, `zrv-converter-macos-x86_64.tar.gz`, and `zrv-converter-macos-arm64.tar.gz`. Each includes both executables, documentation, the color profile, and license, with a separate SHA-256 file. The embedded default profile does not depend on the build machine's source directory. The GUI tries Microsoft YaHei and SimHei on Windows and system Chinese fonts on macOS.

Releases also include individual CLI and GUI executables with platform suffixes and their hashes, such as `zrv-converter-gui-windows-x86_64.exe` and `zrv-converter-gui-macos-arm64`. An individually downloaded macOS binary may require `chmod +x`; the tar.gz package preserves executable permissions. Rerunning a tag replaces assets with matching names without moving the tag.

Binaries are unsigned, not Apple-notarized, and not packaged as macOS `.app` bundles. Push the workflow to the default branch to make the manual entry available. The selected tag must exist and contain the converter source you intend to release.

## CLI usage

Convert to numbered DNGs, compensating for missing frames by default:

```sh
cargo run --release --bin zrv-converter -- Z62V000.ZRV --output frames.dng
```

Output at most 100 frames, including duplicates, and allow overwriting:

```sh
cargo run --release --bin zrv-converter -- Z62V000.ZRV \
  --output frames.dng --limit 100 --force
```

Select a profile, override black level, or disable the profile:

```sh
cargo run --release --bin zrv-converter -- input.ZRV \
  --output frame.dng --color-profile profile.json --black-level 252
cargo run --release --bin zrv-converter -- input.ZRV --output frame.dng --no-profile
```

Export WAV only, or both DNG and WAV:

```sh
cargo run --release --bin zrv-converter -- input.ZRV --wav audio.wav
cargo run --release --bin zrv-converter -- input.ZRV \
  --output frame.dng --wav audio.wav
```

`--output` is a filename prefix, not a single fixed filename. Frame ordinals are appended, such as `frame-0001.dng`. The CLI prints a JSON report containing input/output hashes, geometry, effective depth, ordinals, color settings, timing summary, and optional WAV information.

## Dropped-frame compensation

CLI and GUI default to **duplicate previous**. Explicit missing-frame records are filled using the most recent valid frame's pixels, white balance, and other DNG metadata. Consecutive and trailing gaps are supported; no new motion is interpolated. Leading missing frames have no predecessor and are skipped, with the count reported as `leading_missing_frames`. A stream containing no valid frames produces no DNGs.

```sh
# Default: duplicate the previous frame
./target/release/zrv-converter input.ZRV --output frame.dng --dropped-frames duplicate-previous
# Skip missing frames and retain gaps in filename ordinals
./target/release/zrv-converter input.ZRV --output frame.dng --dropped-frames skip
```

`--limit` caps the number of DNGs actually written, including duplicates. `duplicated_frames` reports inserted frames; `frames` reports total output, and `stream.missing_frames` remains the source missing-frame count. The GUI's “丢帧处理” option uses the same rules.

WAV always covers the full recording timeline, regardless of skip mode or `--limit`. Playing skipped output as a continuous, gapless sequence shortens video duration. Leading gaps require audio alignment using original frame ordinals.

## Library API

```rust,no_run
use std::path::PathBuf;
use zrv_converter::{convert_file, ColorProfile, ConvertOptions};

let report = convert_file(
    std::path::Path::new("input.ZRV"),
    &ConvertOptions {
        output: PathBuf::from("frame.dng"),
        profile: Some(ColorProfile::liveview_default()?),
        black_level: None,
        limit: None,
        force: false,
        export_wav: None,
        dropped_frames: Default::default(),
    },
    |done, total| eprintln!("{done}/{total}"),
)?;
# Ok::<(), Box<dyn std::error::Error>>(())
```

## Tests and compatibility

Run `cargo test` in this directory. Supported Z62 v13 geometry and frame rates match the Python reference converter. Camera-file compatibility and DNG rendering still require verification with actual recordings and RAW-capable applications.
