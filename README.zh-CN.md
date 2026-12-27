<div align="center">
  <img src="docs/imgs/app-icon.png" width="96" height="96" alt="SnapX logo">

  <h1>SnapX</h1>

  <p><strong>打工人利器 · 高效桌面生产力工具</strong></p>
  <p>一款轻量、现代、开源的打工人桌面效率利器，集成截图标注、屏幕贴图、窗口置顶、剪贴板历史与纯文本粘贴、Everything 快速搜索、离线 OCR 与屏幕录制功能。</p>

  <p>
    <a href="snapx/COPYRIGHT"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-81B950?style=flat-square" alt="GPL-3.0-or-later license"></a>
    <img src="https://img.shields.io/badge/Windows-x64%20%7C%20ARM64-0078D4?style=flat-square" alt="Windows x64 and ARM64">
    <img src="https://img.shields.io/badge/C%2B%2B20-00599C?style=flat-square&amp;logo=cplusplus&amp;logoColor=white" alt="Built with C++20">
    <img src="https://img.shields.io/badge/Qt-6.8-2E8B57?style=flat-square&amp;logo=qt&amp;logoColor=white" alt="Built with Qt 6">
    <img src="https://img.shields.io/badge/Rust-A65332?style=flat-square&amp;logo=rust&amp;logoColor=white" alt="Built with Rust">
  </p>

  <p>
    <a href="README.md">English</a> · 简体中文
  </p>
</div>

---

## ✨ 核心特性

- 📸 **区域与智能截图**：支持自由选区、窗口自动识别、全屏、延时截图及长截图拼接。
- ✏️ **丰富标注工具**：内置箭头、图形、序号、文本、高亮、马赛克/模糊及独立图片编辑器。
- 📌 **屏幕贴图与窗口置顶**：可将截图、文件或剪贴板内容置顶悬浮于桌面，并支持一键将任意应用**窗口置顶**（快捷键或鼠标手势快捷切换），对照查阅更高效。
- 📋 **剪贴板历史与纯文本粘贴**：持久化记录文本、富文本、图片与文件路径，支持收藏、拖拽分类排序、**纯文本粘贴**（一键去除格式干扰）及 Windows `CF_UNICODETEXT` 无损中文采集。
- 🔍 **快速搜索与算式计算**：全局快捷键一键呼出悬浮搜索框，集成 **Everything** 毫秒级本地文件检索与四则运算/百分比计算器。
- 🔎 **离线 OCR 与二维码识别**：内置 PaddleOCR 本地文字/表格识别进程（`snapx-ocr-process`）与微信二维码识别。
- 🎬 **屏幕录制**：支持区域/窗口录制及系统声音、麦克风采集，可导出 MP4、GIF、APNG、WebP。
- 🌐 **文本翻译与 MCP 集成**：支持可选的在线翻译服务与 MCP（Model Context Protocol）AI 工具接入。

---

## 📦 安装与使用

1. 前往 **GitHub Releases** 下载最新版本的 `SnapX-Setup.exe`。
2. 运行安装向导完成安装即可使用。

---

## 🛠️ 从源码构建（Windows）

### 环境要求
- Visual Studio 2022（MSVC x64 工具链）
- CMake 3.30+
- Qt 6.8+（`Widgets`、`Svg`、`Network`）
- Rust 工具链（`cargo` / `rustc`）
- `vcpkg` 依赖与 NSIS 打包工具

### 配置与编译

```powershell
cmake -S . -B build/windows-msvc-performance -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH="D:/Qt/6.8.0/msvc2022_64" `
  -DSNAPX_PROJECT_URL="https://github.com/iamkui/SnapX"

cmake --build build/windows-msvc-performance --config Release --target snapx -j 8
```

### 打包安装程序

```powershell
.\.tools\nsis\makensis.exe `
  /DSTAGE_DIR="build\setup-stage" `
  /DOUT_FILE="artifacts\SnapX-Setup.exe" `
  "snapx\packaging\SnapXSetup.nsi"
```

---

## 🙏 致谢（Acknowledgments）

**SnapX** 基于开源项目 **[Snow Shot](https://github.com/mg-chao/snow-shot)**（作者：[mg-chao](https://github.com/mg-chao)）构建与演进，在此向原作者及社区致以诚挚感谢！

同时感谢以下优秀开源项目与工具：
- [Snow Shot](https://github.com/mg-chao/snow-shot) — 核心截图、标注、OCR、录屏与底层架构基础
- [Qt](https://www.qt.io/) & [Ant Design Qt](https://github.com/mg-chao/ant-design-qt) — 跨平台界面框架与组件库
- [PaddleOCR](https://github.com/PaddlePaddle/PaddleOCR) / [OpenCV](https://opencv.org/) / [FFmpeg](https://ffmpeg.org/) — 本地文字识别、二维码解码与音视频编码
- [Everything](https://www.voidtools.com/) — 本地文件极速搜索 IPC 接口

---

## 📄 开源协议

本项目采用 **GNU General Public License v3.0 or later**（`GPL-3.0-or-later`）协议开源，详情请参阅 [snapx/COPYRIGHT](snapx/COPYRIGHT) 与 [LICENSE.md](LICENSE.md)。
