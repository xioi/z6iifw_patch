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
    },
    |done, total| eprintln!("{done}/{total}"),
)?;
# Ok::<(), Box<dyn std::error::Error>>(())
```

## 测试与兼容范围

在项目目录运行 `cargo test`。当前解析器支持的 Z62 v13 画面尺寸和帧率与 Python 参考转换器一致。相机文件兼容性和 DNG 渲染效果仍需使用真机录制的 ZRV 文件及支持 RAW 的软件核验。
