# lvgl-shell

小米平板 4 Plus LTE（cloverplus）Debian 镜像上的第一版 **LVGL 主界面原型**。

本程序是 **Wayland 或 X11 上的普通客户端窗口**：在已有会话里与 LXQt、Xfce 等桌面程序并存。它不是合成器，不会独占 DRM/KMS 或 fbdev，也不会嵌入 Firefox 窗口——浏览器以独立进程、独立窗口启动。

**不要用本程序替换 greetd → labwc + LXQt 的开机会话（Wayland 镜像）。** 在原型能稳定运行、并且明确要求改会话之前，应继续从终端或桌面快捷方式手动启动。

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

单个可执行文件 **同时链接** LVGL 官方的 Wayland（SHM）与 X11 驱动。需要：`cmake`、`ninja`、`pkg-config`、`wayland-scanner`（Debian：`libwayland-bin`）、`wayland-protocols`，以及对应架构的开发包：

| 用途 | Debian 包名（本机 amd64） | 交叉编译 aarch64 时 |
| --- | --- | --- |
| Wayland 客户端 | `libwayland-dev` | `libwayland-dev:arm64` |
| Wayland 键盘 | `libxkbcommon-dev` | `libxkbcommon-dev:arm64` |
| X11 客户端 | `libx11-dev` | `libx11-dev:arm64` |
| 字体渲染 | `libfreetype-dev` | `libfreetype-dev:arm64` |
| 协议文件 | `wayland-protocols` | 同上（架构无关） |

交叉编译再加 `gcc-aarch64-linux-gnu`，并启用 multiarch（`dpkg --add-architecture arm64`）。

在本目录执行：

```bash
# 给平板用的 aarch64 / glibc 二进制（默认）
make

# 可选：在本机图形会话下试跑的 x86_64 构建
make native
```

产物（被 `.gitignore` 忽略，不提交）：

- `bin/lvgl-shell` — aarch64（交叉编译）
- `bin/lvgl-shell-x86_64` — 仅在执行 `make native` 后存在

构建目录是 `obj-aarch64/`、`obj-native/`。

若 CMake 在配置 FreeType 时失败，见下方「LVGL v9.6.0 CMake 规避」。

## 显示后端如何选择（类浏览器行为）

启动时会把选用结果和 **依据** 打到 stderr。顺序如下：

1. **`LVGL_SHELL_BACKEND`** — 显式覆盖（ spirit 类似 `GDK_BACKEND` / Chromium `--ozone-platform`）。取值：`wayland`、`x11`（亦接受 `wl`、`xcb`）。
2. 否则若设置了 **`WAYLAND_DISPLAY`**（或 `WAYLAND_SOCKET`）→ Wayland。
3. 否则若设置了非空的 **`DISPLAY`** → X11。
4. 否则看 **`XDG_SESSION_TYPE`**（`wayland` / `x11`）。
5. 若首选后端初始化失败，且另一后端在环境中 **看起来可用**，则自动回退并记录原因。
6. 若都不可用，以明确错误退出。

示例：

```bash
# 在纯 X11 + slim Xfce 镜像上（只有 DISPLAY）
./lvgl-shell

# 强制与自动检测相反的后端
LVGL_SHELL_BACKEND=wayland ./lvgl-shell
LVGL_SHELL_BACKEND=x11 ./lvgl-shell
```

Wayland 下仍使用 LVGL 官方 **SHM** 后端（`wl_shm`），无需 EGL。X11 下使用 LVGL 官方 X11 窗口驱动；最大化/全屏通过 `_NET_WM_STATE` 请求（依赖窗口管理器）。

## 运行

把 `bin/lvgl-shell` 拷到设备，在 **已登录的图形会话** 中执行：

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

- **Wayland**：需要有效的 `WAYLAND_DISPLAY` 与 `XDG_RUNTIME_DIR`（图形登录后通常已有）。
- **X11**：需要有效的 `DISPLAY`。

按 Esc 或关闭窗口退出。

中文字体按以下顺序查找：`--font` / `LVGL_SHELL_FONT`，可执行文件旁的 `fonts/` 目录，然后是镜像里常见的

- `/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc`（`fonts-noto-cjk`）
- `/usr/share/fonts/truetype/wqy/wqy-microhei.ttc`（`fonts-wqy-microhei`）

找不到时仍可启动，但中文会显示为方框，并在界面上给出提示。

## 界面里有什么

- **顶栏**：本地时钟（时:分）、日期与星期、Wi-Fi 和电池指示
- **状态卡片**：电池（读 `/sys/class/power_supply`）、Wi-Fi（读 `/sys/class/net/*/operstate`）、日期时间
- **快捷方式**：浏览器、终端、文件管理器（`fork`/`execvp` 独立进程）
- 启动出的程序是独立窗口，不嵌入 LVGL；子进程会按当前会话继承 Wayland 或 X11 相关环境变量

## LVGL v9.6.0 CMake 规避

LVGL v9.6.0 通过 pkg-config 解析 FreeType 时，会把无效参数传给 `lvgl_link_pkg_config()`，导致 CMake 配置失败。本仓库 **不给子模块打补丁**，而是在 `cmake/lvgl-freetype-workaround.cmake` 里改用 `find_package(Freetype)`。详见 [docs/DESIGN.md](docs/DESIGN.md) 第 8 节。

## 尚未完成

- 屏幕键盘（OSK）与完善的中文输入
- 开机自启 / 用本程序替换 LXQt
- 打成 `.deb` 或写入精简镜像
- 旋转、亮度、真正的 NM 网络名与精确电量图标
- 作为桌面壳层的窗口切换、多工作区、通知
- 触屏手势与按 1920×1200 / 旋转后的自适应布局

许可：本仓库中的壳层代码可随 cloverplus 移植使用。`third_party/lvgl` 遵循 [LVGL 上游许可证](https://github.com/lvgl/lvgl/blob/master/LICENSE)（MIT）。