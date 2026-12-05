**中文** | [English](README.en.md)

# ZRV 转换器

这是 ZRV v13 转 DNG 的 Rust 实现，包含可复用的 `zrv_converter` 库和两个可执行程序：

- `zrv-converter`：命令行转换器。
- `zrv-converter-gui`：基于 egui/eframe 的桌面图形界面，支持原生文件选择器和转换进度。GUI 需要启用 `gui` feature。

核心库负责解析 Nikon Z 6II C 1.70 的 ZRV v13 容器、解码 Nikon F0 无损 RAW 帧、写入未压缩 16-bit Bayer DNG、将录制的白平衡增益写入 `AsShotNeutral`，并导出容器内的立体声 PCM WAV。10-bit DNG 使用 `WhiteLevel=1023`；12-bit DNG 使用色彩配置中的白电平。默认色彩配置随项目保存在 `README.profile.json`，与仓库中的 `tools/z62_liveview_color_profile.json` 内容相同。

## 编译

建议使用 Rust 1.85 或更新版本；启用 GUI 时 Cargo 需要解析 edition 2024 的间接依赖。

在 `zrv_converter` 目录运行：

```sh
# 编译命令行版本
cargo build --release --bin zrv-converter

# 编译 egui 图形界面版本
cargo build --release --features gui --bin zrv-converter-gui
```

编译完成后，可执行文件位于：

```text
target/release/zrv-converter
target/release/zrv-converter-gui
```

macOS 上 GUI 可直接启动：

```sh
./target/release/zrv-converter-gui
```

GUI 可选择 ZRV 输入文件、DNG 输出文件名前缀和可选色彩配置；也可限制转换帧数并选择是否覆盖已有文件。转换在后台执行，窗口显示进度。

## GitHub 自动构建与发布

`.github/workflows/zrv-converter.yml` 仅支持手动触发。在 GitHub Actions 中选择「Build and release ZRV Converter」→「Run workflow」，填写已推送的版本标签 `release_tag`（例如 `v0.4.3`）。流程会检出该标签的源码，在 Windows x86_64、macOS Intel x86_64 和 macOS Apple Silicon arm64 原生 runner 上分别测试和构建 CLI、GUI；三个平台全部成功后，创建或更新该标签的 GitHub Release。推送代码、标签和 PR 均不会自动触发。

Windows 包为 `zrv-converter-windows-x86_64.zip`；macOS 包为 `zrv-converter-macos-x86_64.tar.gz` 和 `zrv-converter-macos-arm64.tar.gz`。每包包含两个可执行文件、中文 README、色彩配置和许可证，并附带 SHA-256 校验文件。默认色彩配置嵌入程序，不依赖编译机器上的源码目录。GUI 优先使用系统中文字体，Windows 尝试微软雅黑和黑体，macOS 使用系统中文字体。

Release 同时提供带平台后缀的 CLI 和 GUI 独立可执行文件及各自 SHA-256，例如 `zrv-converter-gui-windows-x86_64.exe`、`zrv-converter-gui-macos-arm64`。macOS 独立下载后可能需要 `chmod +x`，推荐使用保留执行权限的 tar.gz 包。重跑同一标签会替换同名附件，不更改标签指向。

产物未进行代码签名或 Apple 公证，也未封装为 macOS `.app`。请先把 workflow 推送到默认分支，使手动入口可用；所填标签必须存在且包含要发布的转换器源码。

## 命令行用法

将全部有效帧转换为编号 DNG：

```sh
cargo run --release --bin zrv-converter -- Z62V000.ZRV --output frames.dng
```

只转换前 100 帧，并允许覆盖同名文件：

```sh
cargo run --release --bin zrv-converter -- Z62V000.ZRV \
  --output frames.dng --limit 100 --force
```

指定色彩配置、覆盖黑电平或不使用色彩配置：

```sh
cargo run --release --bin zrv-converter -- input.ZRV \
  --output frame.dng --color-profile profile.json --black-level 252
cargo run --release --bin zrv-converter -- input.ZRV --output frame.dng --no-profile
```

仅导出嵌入的 WAV，或同时输出 DNG 和 WAV：

```sh
cargo run --release --bin zrv-converter -- input.ZRV --wav audio.wav
cargo run --release --bin zrv-converter -- input.ZRV \
  --output frame.dng --wav audio.wav
```

`--output` 指定文件名前缀，不是单帧固定文件名。输出会追加帧序号，例如 `frame-0001.dng`。CLI 在标准输出中打印 JSON 报告，包括输入/输出哈希、画面尺寸、有效位深、帧序号、色彩设置、流计时摘要和可选 WAV 信息。

## 丢帧补偿

CLI 和 GUI 默认选择「复制上一帧」。根据 ZRV 中明确记录的缺帧位置，复制最近有效帧的像素、白平衡和其他 DNG 元数据，中间及末尾连续缺帧均会补齐；不会插值生成新画面。首个有效帧之前没有上一帧，因此跳过这些缺帧，并在报告的 `leading_missing_frames` 中记录；全片无有效帧时不输出 DNG。

```sh
# 默认补帧
./target/release/zrv-converter input.ZRV --output frame.dng --dropped-frames duplicate-previous
# 跳过缺帧，文件编号保留原始帧号间隙
./target/release/zrv-converter input.ZRV --output frame.dng --dropped-frames skip
```

`--limit` 限制实际输出的 DNG 数量，包含复制帧。报告的 `duplicated_frames` 是补帧数，`frames` 是输出总数，`stream.missing_frames` 仍为源文件缺帧数。GUI 的「丢帧处理」选项使用同样规则。

WAV 始终按原录制时间轴完整导出，不因跳过缺帧或 `--limit` 缩短。跳过模式若将输出作为连续序列播放，会缩短画面时长；开头缺帧被跳过时，也需按原始帧号对齐音频。

## 库接口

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

## 测试与兼容范围

在项目目录运行 `cargo test`。当前解析器支持的 Z62 v13 画面尺寸和帧率与 Python 参考转换器一致。相机文件兼容性和 DNG 渲染效果仍需使用真机录制的 ZRV 文件及支持 RAW 的软件核验。
