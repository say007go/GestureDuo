<p align="center">
  <img src="assets/icon-256.png" width="96" height="96" alt="GestureDuo Icon" />
</p>

<h1 align="center">GestureDuo</h1>

<p align="center">
  轻量、原生、高流畅度的 Windows 11 鼠标与触控板手势效率工具<br/>
  纯 C++17 + Direct2D / DirectWrite 矢量绘制 · 单文件绿色运行 · 极低内存占用
</p>

<p align="center">
  <a href="https://github.com/say007go/GestureDuo">GitHub 仓库</a> ·
  <a href="#功能特性">功能特性</a> ·
  <a href="#快速使用">快速使用</a> ·
  <a href="#从源码构建">从源码构建</a>
</p>

---

## 功能特性

- **双设备统一管理（Mouse + Touchpad）**
  - **鼠标**：支持自由手势轨迹、三层八方向**手势轮盘**、以及右键 + 滚轮（上/下/中键/左倾/右倾）组合。
  - **触控板**：基于 Windows Raw Input 识别自定义多指手势（保留单指固定 + 另一指滑动），不拦截系统自带三指/四指手势。
- **三合一高效工作台（`Ctrl+1/2/3` 切换）**
  - **动作管理**：内置 7 大类共 69 项常用系统与应用预设动作、64 个 Microsoft Fluent UI 矢量图标；支持直接**拖拽动作行排序**（含跨页自动滚屏）、随时从预设库替换已有动作的执行操作、自定义快捷键、启动程序/网址、窗口控制，以及按进程名/选窗限定适用范围。
  - **手势轮盘**：右键拖动触发，半透明磨砂玻璃视觉与连续实线指针指示；内圈/中圈/隐藏外圈共 24 个槽位，支持拖拽绑定与交换、边缘防溢出保护、圆心取消。
  - **屏幕四角快捷键**：鼠标移至任意显示器四角即可触发预设或自定义 Win 组合键，支持防误触与 12px 离角防重触。
- **Windows 11 Fluent 2 视觉与极致性能**
  - 采用 **Direct2D + DirectWrite** 软件渲染，设置窗口与轮盘共用绘图资源，连续操作时复用矢量图标缓存。
  - 原生支持浅色 / 深色 / 跟随系统主题、高分屏 DPI 适配与系统托盘驻留。
  - 设置窗口隐藏到托盘后释放绘图资源。轮盘收起并空闲约 3 秒后回收缓存。Windows 11 单机测试中，后台冷启动私有内存约 2–3 MiB，使用轮盘和设置窗口后回到后台约 5–7 MiB。绘制期间占用较高，实际值随系统环境和显示缩放变化。
- **绿色便携 & 安全试用**
  - 单文件 `.exe` 零运行库依赖，同目录 `GestureDuo.json` 保存全部配置；设置面板内置**一键导出 / 导入**配置备份与 JSON 校验。
  - 首次启动默认「仅识别 · 不执行」预览模式，确认无冲突后再在设置中开启执行；支持开机静默托盘自启动（`--background`）。

---

## 快速使用

1. 下载并运行 `GestureDuo.exe`（请放在可写目录，首次启动会在同目录生成 `GestureDuo.json`）。
2. 为避免手势冲突，请先关闭其他手势软件。
3. 在其他应用中测试识别效果，确认无误后点击右上角齿轮 → 打开「识别后执行动作」。
4. 关闭主窗口后程序驻留系统托盘，左键托盘图标恢复窗口，右键可快速暂停、切换模式或退出。

---

## 从源码构建

环境要求：Windows 10/11、PowerShell 7、[LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw)（确保 `clang++` 在 `PATH` 中，或设置环境变量 `$env:LLVM_MINGW_BIN`）。

```powershell
pwsh -File ./build.ps1
```

构建脚本会自动完成：
1. 编译资源文件与 C++17 静态可执行程序（`checks/GestureDuo.exe`）。
2. 执行内置回归测试（`--test`）、托盘与钩子烟测（`--smoke`）、后台启动测试（`--smoke-background`）。
3. 导出各页面浅色/深色及 150% DPI 检查图至 `checks/`，并将最终产物复制到 `release/GestureDuo.exe`。

---

## 开源许可与致谢

- 本项目采用 [MIT License](LICENSE) 开源。
- 内置 64 个矢量图标来自 [Microsoft Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons)（MIT License），原始素材与许可见 `src/fluent/`。

---

## 开发者信息

- **开发者**：圣婴
- **微信**：`say007go`
- **项目地址**：https://github.com/say007go/GestureDuo
