# lvgl-shell

小米平板 4 Plus LTE（cloverplus）Debian 镜像上的第一版 **LVGL 主界面原型**。

本程序是普通 **Wayland 客户端**，在已有的 **labwc** 会话里开一个窗口，与 LXQt 及其他程序并存。它不是合成器，也不会独占 DRM/KMS 或 fbdev，更不会嵌入 Firefox 窗口——浏览器以独立进程、独立 Wayland 窗口启动。

**不要用本程序替换 greetd → labwc + LXQt 的开机会话。** 在原型能稳定运行、并且明确要求改会话之前，应继续从 LXQt 的 QTerminal（或桌面快捷方式）手动启动。

设计说明（目标、架构、界面、启动方式和已知限制）见 [docs/DESIGN.md](docs/DESIGN.md)。

## 克隆

LVGL 以 **git 子模块** 引用，钉在官方发行 tag **v9.6.0**（提交 `80ca777e37a2b176770726a02e07a6fb79ef0b39`）。请使用：

```bash
git clone --recurse-submodules <本仓库 URL>
cd lvgl-shell
```

如果已经克隆但子模块是空的：

```bash
git submodule update --init --recursive
```

子模块路径为 `third_party/lvgl`，远程是 [https://github.com/lvgl/lvgl](https://github.com/lvgl/lvgl)。本仓库 **不修改** 子模块里的任何文件。

## 编译

需要：`cmake`、`ninja`、`pkg-config`、`wayland-scanner`（Debian 包 `libwayland-bin`）、`wayland-protocols`，以及对应架构的 `libwayland-dev`、`libxkbcommon-dev`、`libfreetype-dev`。交叉编译再加 `gcc-aarch64-linux-gnu`，并用 multiarch 安装 `*:arm64` 开发包。

在本目录执行：

```bash
# 给平板用的 aarch64 / glibc 二进制（默认）
make

# 可选：在本机 labwc 下试跑的 x86_64 构建
make native
```

产物（被 `.gitignore` 忽略，不提交）：

- `bin/lvgl-shell` — aarch64（交叉编译）
- `bin/lvgl-shell-x86_64` — 仅在执行 `make native` 后存在

构建目录是 `obj-aarch64/`、`obj-native/`。

若 CMake 在配置 FreeType 时失败，见下方「LVGL v9.6.0 CMake 规避」。

## 在 labwc 下运行

把 `bin/lvgl-shell` 拷到平板（例如用户家目录），在 **已经登录的 labwc + LXQt 会话** 里打开 QTerminal：

```bash
chmod +x ./lvgl-shell
./lvgl-shell
```

默认会请求最大化。常用选项：

```bash
./lvgl-shell --windowed              # 普通窗口 1280×800
./lvgl-shell --fullscreen            # 请求全屏
./lvgl-shell --width 1920 --height 1200
./lvgl-shell --font /path/to/NotoSansCJK-Regular.ttc
```

也可用环境变量：`LVGL_SHELL_WIDTH`、`LVGL_SHELL_HEIGHT`、`LVGL_SHELL_FONT`、`LVGL_SHELL_FULLSCREEN=1`。

需要有效的 `WAYLAND_DISPLAY` 和 `XDG_RUNTIME_DIR`（图形登录后通常已经有了）。按 Esc 或关闭窗口退出。

中文字体按以下顺序查找：`--font` / `LVGL_SHELL_FONT`，可执行文件旁的 `fonts/` 目录，然后是镜像里常见的

- `/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc`（`fonts-noto-cjk`，v13 镜像已预装）
- `/usr/share/fonts/truetype/wqy/wqy-microhei.ttc`（`fonts-wqy-microhei`）

找不到时仍可启动，但中文会显示为方框，并在界面上给出提示。

## 界面里有什么

- **顶栏**：本地时钟（时:分）、日期与星期、Wi-Fi 和电池指示
- **状态卡片**：电池（读 `/sys/class/power_supply`）、Wi-Fi（读 `/sys/class/net/*/operstate`）、日期时间。读不到时显示占位文字，不会崩溃
- **快捷方式**：
  - **浏览器** — 依次尝试 `tablet-firefox`、`firefox-esr`、`firefox`、`x-www-browser` 等，最后才是 `xdg-open about:blank`。全部没有则弹出提示，程序继续运行
  - **终端** — `qterminal` 等
  - **文件** — `pcmanfm-qt` 等
- 启动出的程序是独立进程，走 Wayland，不嵌入 LVGL

## LVGL v9.6.0 CMake 规避

LVGL v9.6.0 通过 pkg-config 解析 FreeType 时，会把无效参数传给 `lvgl_link_pkg_config()`，导致 CMake 配置失败。本仓库 **不给子模块打补丁**，而是在 `cmake/lvgl-freetype-workaround.cmake` 里改用 `find_package(Freetype)`，并用 pkg-config 提供交叉编译路径提示。详见 [docs/DESIGN.md](docs/DESIGN.md) 第 8 节。

## 尚未完成

- 屏幕键盘（OSK）与完善的中文输入（系统 fcitx 等对 LVGL 客户端未必直接可用）
- 开机自启 / 用本程序替换 LXQt
- 打成 `.deb` 或写入精简镜像
- 旋转、亮度、真正的 NM 网络名与精确电量图标
- 作为桌面壳层的窗口切换、多工作区、通知
- 触屏手势与按 1920×1200 / 旋转后的自适应布局（目前按 1280×800 再最大化）

许可：本仓库中的壳层代码可随 cloverplus 移植使用。`third_party/lvgl` 遵循 [LVGL 上游许可证](https://github.com/lvgl/lvgl/blob/master/LICENSE)（MIT）。
