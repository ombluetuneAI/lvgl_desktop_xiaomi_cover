# lvgl-shell 设计说明

本文说明小米平板 4 Plus LTE（cloverplus）Debian 系统上，第一版 LVGL 主界面的目标、架构和已知限制。实现细节以仓库里的源码为准；本文帮助后续改界面或接到系统会话时对齐约束。

## 1. 目标

做一个可以在平板上运行的 **LVGL 主界面雏形**：

- 它是 **Wayland 或 X11 下的普通客户端窗口**，和 LXQt、Xfce、终端、浏览器等一起由合成器或 X11 窗口管理器管理。
- **不是合成器**，也不能把别人的窗口嵌进 LVGL。Firefox 等程序必须以独立进程、独立窗口打开。
- **现阶段不替换 LXQt，也不改开机会话。** 系统仍应保持 `greetd → labwc + LXQt`。本程序由用户在已登录的桌面里手动启动（例如 QTerminal 里运行 `./lvgl-shell`）。等主界面真正可用、并且明确要求再改会话时，再考虑用它替换 LXQt。
- 界面面向中文：UTF-8，运行时加载系统里常见的 CJK 字体（如 Noto Sans CJK SC / 文泉驿微米黑）。
- 交叉编译为 aarch64、glibc 的单个可执行文件，便于以后拷到平板上试跑。本仓库不负责刷机、不写入 Debian 镜像、不打包进发行版，除非另有安排。

## 2. 非目标（第一版明确不做）

- 自己管理显示设备（DRM/KMS、fbdev）。那种模式会和 labwc 抢设备，不能并存。
- 在 LVGL 里嵌入浏览器或其它外部窗口。
- 卸载、禁用或改掉 greetd、labwc、LXQt。
- 开机自启、做成 `.deb`、写进精简镜像。
- 完整的桌面壳层（任务切换、工作区、通知中心、系统设置面板等）。

## 3. 架构

```
# Wayland 镜像（cloverplus 默认）
greetd → labwc → LXQt / lvgl-shell / 其它客户端

# 传统 X11 镜像（例如 slim + Xfce）
display manager → Xfce → lvgl-shell / 其它 X11 客户端
```

- **LVGL** 同时编入官方 **Wayland**（`xdg-shell` + **SHM** / `wl_shm`）与 **X11** 驱动；**运行时只启用其一**，由环境变量决定（见下）。
- Wayland 路径：输入由 compositor 经 Wayland 协议送达。主循环：`lv_timer_handler()` + `poll()` 等待 Wayland 套接字。
- X11 路径：输入与 expose 由 LVGL X11 驱动内的定时器处理。主循环：`lv_timer_handler()` + 短 `usleep`。
- 本仓库只维护壳层代码（`src/`、`lv_conf.h`、CMake/Makefile）。**LVGL 本身以 git 子模块引用**，钉在官方发行 tag 上，源码不作任何修改。配置通过仓库根目录的 `lv_conf.h` 传入（`LV_BUILD_CONF_PATH`）。

主要模块：

| 文件 | 职责 |
| --- | --- |
| `src/main.c` | 参数、后端选择、初始化 LVGL 窗口、事件循环、退出 |
| `src/display_env.c` | 后端选择规则（读环境变量，不拉入 X11/Wayland 头文件） |
| `src/display_backend.c` | 打开/关闭窗口、输入绑定、Wayland poll 与 X11 预检 |
| `src/ui.c` | 顶栏、状态卡片、快捷方式、短暂提示（toast） |
| `src/status.c` | 从 sysfs 读电池和 Wi-Fi 链路状态 |
| `src/launch.c` | 在 PATH 中查找命令并以独立进程启动（失败只提示，不崩溃） |
| `src/fonts.c` | 用 FreeType 加载 CJK 字体；找不到则退回内置拉丁字体 |
| `lv_conf.h` | 同时打开 Wayland SHM 与 X11、FreeType、XRGB8888，关闭示例/演示 |
| `cmake/aarch64-linux-gnu.cmake` | aarch64 交叉编译与 multiarch pkg-config |
| `cmake/lvgl-freetype-workaround.cmake` | 规避上游 CMake 问题（见第 8 节），不改子模块 |

## 4. 第一版界面

默认窗口约 1280×800，并向合成器请求最大化。命令行可改为普通窗口或全屏。布局尚未按平板的 1920×1200 或旋转后的分辨率精细设计。

界面包含：

1. **顶栏（panel）**
   - 左侧：本地时钟（时:分）、日期与星期（中文）。
   - 右侧：Wi-Fi 指示、电池指示（能读到 sysfs 就显示真实数据，否则显示占位，例如「电池 --」）。
2. **问候与说明文字**，标明这是原型、作为普通客户端窗口运行。
3. **状态卡片**
   - 电池：`/sys/class/power_supply` 下 type 为 Battery 的设备，读取 `capacity` / `status`。
   - Wi-Fi：遍历 `/sys/class/net/*/wireless`，读取 `operstate`。
   - 日期时间：与顶栏同步，每秒刷新。
4. **快捷方式磁贴**（触控友好的大按钮）
   - 浏览器、终端、文件。
5. **底部提示条**：启动结果或「未找到浏览器」等，数秒后消失。

按 Esc 或关闭窗口退出。系统窗口装饰（若有）与程序内部界面并存即可。

### 显示后端选择

启动时 stderr 会打印选用的后端及依据。规则（与 README 一致）：

1. `LVGL_SHELL_BACKEND=wayland|x11` 显式覆盖；
2. 否则 `WAYLAND_DISPLAY` / `WAYLAND_SOCKET` → Wayland；
3. 否则非空 `DISPLAY` → X11；
4. 否则 `XDG_SESSION_TYPE`；
5. 首选连接失败且另一后端在环境中可用 → 回退并记录原因；
6. 均失败 → 非零退出。

`src/display_env.c` 实现 1–4 的纯环境变量逻辑；`src/display_backend.c` 在 `lv_init()` 之前做轻量会话预检（例如 X11 的 `XOpenDisplay`），避免无显示时过早初始化 LVGL。

## 5. 快捷方式如何启动外部程序

快捷方式 **不会** 在 LVGL 里画一个「浏览器控件」，而是：

1. 在 `PATH` 里按候选列表查找可执行文件；
2. `fork` + `execvp` 启动，子进程进入新会话（`setsid`），避免以后在终端里 Ctrl+C 把外部程序一起杀掉；
3. 继承当前环境；若检测到 Wayland 会话则设置 `GDK_BACKEND=wayland`、`QT_QPA_PLATFORM=wayland`、`MOZ_ENABLE_WAYLAND=1`；若检测到 X11 则设置 `GDK_BACKEND=x11`、`QT_QPA_PLATFORM=xcb`；
4. 对 `SIGCHLD` 使用 `SA_NOCLDWAIT`，避免僵尸进程；
5. 全部候选都不存在时，用 toast 提示，主程序继续运行。

候选顺序：

- **浏览器**：`tablet-firefox`（镜像里带 Mesa 变通的包装脚本）→ `firefox-esr` → `firefox` → `x-www-browser` → `chromium` / `chromium-browser` → `epiphany`；再不行则 `xdg-open about:blank`。精简镜像若未预装 Firefox，应优雅失败而不是崩溃。
- **终端**：`qterminal`、`x-terminal-emulator` 等。
- **文件**：`pcmanfm-qt` 等，并传入 `$HOME` 作为起始目录。

这些程序各自在本机图形栈上开新窗口。

## 6. 字体查找

启用 LVGL 的 FreeType 支持。`lv_init()` 会初始化 FreeType；本程序再按下面顺序找字体文件：

1. 命令行 `--font` 或环境变量 `LVGL_SHELL_FONT`；
2. 可执行文件所在目录下的 `fonts/`（例如 `NotoSansCJK-Regular.ttc`、`wqy-microhei.ttc`）；
3. Debian 上常见路径，尤其是本机镜像已经预装的：
   - `/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc`（`fonts-noto-cjk`）
   - `/usr/share/fonts/truetype/wqy/wqy-microhei.ttc`（`fonts-wqy-microhei`）
   - 以及若干 Noto SC / Source Han / Droid 回退路径。

找到后加载多档字号（约 18–40px）。找不到时仍可启动，中文可能显示为方框，并在界面上给出安装提示。

说明：集合字体（TTC）由 FreeType 打开时默认使用 0 号 face。Noto Sans CJK 的 0 号通常是日文家族，但 CJK 统一汉字仍可显示中文。

## 7. 构建与运行

详见仓库根目录 [README.md](../README.md)。要点：

- 克隆：`git clone --recurse-submodules <本仓库 URL>`。若已经克隆但没有子模块：`git submodule update --init --recursive`。
- 编译：`make`（默认交叉编译 aarch64），可选 `make native` 得到本机试跑二进制。
- 运行：在已有 **Wayland 或 X11** 图形会话中执行 `./lvgl-shell`；Wayland 需要 `WAYLAND_DISPLAY` / `XDG_RUNTIME_DIR`，X11 需要 `DISPLAY`。可用 `LVGL_SHELL_BACKEND` 覆盖自动检测。
- 产物写到 `bin/`，构建目录是 `obj-aarch64/`、`obj-native/`；它们被 `.gitignore` 忽略，不应提交。

交叉编译链接的是构建主机上 Debian multiarch 的 arm64 库。除 Wayland 相关 SONAME 外，X11 侧依赖 `libX11.so.6`。在对应架构上安装 `libwayland-dev`、`libx11-dev`、`libxkbcommon-dev`、`libfreetype-dev`（及 `:arm64` 变体）即可。

## 8. 与上游 LVGL 的关系，以及 CMake 规避

- 子模块路径：`third_party/lvgl`，远程为 [lvgl/lvgl](https://github.com/lvgl/lvgl)。
- 钉在官方发行 tag（见 README 中的具体 tag）。允许处于该 tag 的分离头指针（detached HEAD）。
- **禁止修改子模块内的任何源码或构建脚本。** 配置只通过本仓库的 `lv_conf.h` 和 CMake 变量完成。

LVGL v9.6.0 的 `env_support/cmake/dependencies/freetype.cmake` 在走 pkg-config 时，会把 `CMAKE_PACKAGE` 传给并不接受该参数的 `lvgl_link_pkg_config()`，导致配置失败。本仓库用 `cmake/lvgl-freetype-workaround.cmake` 在 `add_subdirectory(third_party/lvgl)` **之前**：

- 关闭 `LV_USE_PKG_CONFIG_FREETYPE`，打开 `LV_USE_FIND_PACKAGE_FREETYPE`，从而避开那条有问题的分支；
- 先用（交叉编译时已指向目标架构的）pkg-config 查出 include / library 路径，再 `find_package(Freetype)`，保证链接到正确的 `libfreetype`。

上游若在后续 tag 中修复此问题，可以删除该规避文件并恢复默认的 pkg-config 解析。

## 9. 已知缺口

- **屏幕键盘（OSK）**：本程序未内置；系统 fcitx 等输入法对 LVGL 客户端是否可用尚未验证。
- **开机自启 / 替换 LXQt**：刻意未做，以免改掉现有会话。
- **未写入 Debian 镜像**，也尚未打成 `.deb`。
- **布局未按 1920×1200 或旋转** 做自适应；目前按 1280×800 再请求最大化。
- 电池与 Wi-Fi 只反映 sysfs 的容量和链路 up/down，没有 NetworkManager 的 SSID、精确信号、充电动画等。
- 没有亮度、旋转控制，没有窗口切换、多任务、通知。
- 触屏手势（如滑动翻页）和 HiDPI 精细调参还没有。

## 10. 以后可能的演进

在本原型能稳定作为普通窗口运行之后，再单独讨论：

- 把 LVGL 主界面做成 labwc 会话里的「桌面层」，逐步减少对 LXQt 面板/桌面的依赖，但 **继续保留 labwc**；
- 打包、写入精简镜像、或配置 greetd 自动启动；
- 按屏幕分辨率和方向做布局；补 OSK 与中文输入。

在用户明确同意之前，不要改开机会话。
