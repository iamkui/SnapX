<div align="center">
  <img src="docs/imgs/app-icon.png" width="96" height="96" alt="SnapX logo">

  <h1>SnapX</h1>

  <p><strong>The Ultimate Workplace Productivity Toolkit</strong></p>
  <p>Capture · Search · Annotate · Clipboard · Always-on-Top — A fast, modern, open-source desktop efficiency toolkit built for everyday work.</p>

  <p>
    <a href="snapx/COPYRIGHT"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-81B950?style=flat-square" alt="GPL-3.0-or-later license"></a>
    <img src="https://img.shields.io/badge/Windows-x64%20%7C%20ARM64-0078D4?style=flat-square" alt="Windows x64 and ARM64">
    <img src="https://img.shields.io/badge/C%2B%2B20-00599C?style=flat-square&amp;logo=cplusplus&amp;logoColor=white" alt="Built with C++20">
    <img src="https://img.shields.io/badge/Qt-6.8-2E8B57?style=flat-square&amp;logo=qt&amp;logoColor=white" alt="Built with Qt 6">
    <img src="https://img.shields.io/badge/Rust-A65332?style=flat-square&amp;logo=rust&amp;logoColor=white" alt="Built with Rust">
  </p>

  <p>
    English · <a href="README.zh-CN.md">简体中文</a>
  </p>
</div>

---

## ✨ Features

- 📸 **Screenshot & Smart Selection**: Region, window, monitor, delayed, and scrolling screenshot capture with UI element auto-detection.
- ✏️ **Rich Annotation**: Arrows, shapes, numbered steps, text, highlighter, mosaic/blur, and an integrated image editor.
- 📌 **Pin to Screen & Always on Top**: Float captured images, files, or clipboard contents above other windows, or toggle **Always on Top** for any application window with global shortcuts or mouse gestures.
- 📋 **Clipboard History & Plain-Text Paste**: Persistent text, HTML, image, and file URL history with favorites, drag-to-reorder categories, one-key **plain-text paste** (strip formatting), and lossless Windows `CF_UNICODETEXT` capture.
- 🔍 **Quick Search & Calculator**: Global-hotkey floating launcher integrating **Everything** instant file search (`Alt+Space` / customizable) plus a built-in arithmetic & percentage calculator.
- 🔎 **Local OCR & QR Recognition**: Offline PaddleOCR text/table recognition (`snapx-ocr-process`) and WeChat QR code detection.
- 🎬 **Screen Recording**: Region and window recording with system/microphone audio and MP4, GIF, APNG, and WebP export.
- 🌐 **Translation & AI Integration**: Optional text translation and Model Context Protocol (MCP) server integration.

---

## 📦 Installation

1. Download the latest `SnapX-Setup.exe` from **GitHub Releases**.
2. Run `SnapX-Setup.exe` and follow the setup wizard.

---

## 🛠️ Building from Source (Windows)

### Prerequisites
- Visual Studio 2022 (MSVC x64 toolset)
- CMake 3.30+
- Qt 6.8+ (`Widgets`, `Svg`, `Network`)
- Rust toolchain (`cargo` / `rustc`)
- `vcpkg` dependencies & NSIS (included under `.tools/` if bootstrapped)

### Configure & Build

```powershell
cmake -S . -B build/windows-msvc-performance -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH="D:/Qt/6.8.0/msvc2022_64" `
  -DSNAPX_PROJECT_URL="https://github.com/iamkui/SnapX"

cmake --build build/windows-msvc-performance --config Release --target snapx -j 8
```

### Package Windows Installer

```powershell
.\.tools\nsis\makensis.exe `
  /DSTAGE_DIR="build\setup-stage" `
  /DOUT_FILE="artifacts\SnapX-Setup.exe" `
  "snapx\packaging\SnapXSetup.nsi"
```

---

## 🙏 Acknowledgments

SnapX is built upon and deeply inspired by the open-source project **[Snow Shot](https://github.com/mg-chao/snow-shot)** by **mg-chao**.  
Special thanks to **Snow Shot** and the following open-source projects:

- [Snow Shot](https://github.com/mg-chao/snow-shot) — Core screenshot, annotation, OCR, recording, and multi-platform architecture
- [Qt](https://www.qt.io/) & [Ant Design Qt](https://github.com/mg-chao/ant-design-qt) — Cross-platform UI framework & design components
- [PaddleOCR](https://github.com/PaddlePaddle/PaddleOCR) / [OpenCV](https://opencv.org/) / [FFmpeg](https://ffmpeg.org/) — Local OCR, QR decoding, and media encoding
- [Everything](https://www.voidtools.com/) — Instant local file search IPC

---

## 📄 License

This project is licensed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`). See [snapx/COPYRIGHT](snapx/COPYRIGHT) and [LICENSE.md](LICENSE.md) for details.
