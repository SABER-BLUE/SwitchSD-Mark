# SwitchSD Mark 1.4.1

Nintendo Switch 的 microSD 和机身 eMMC 文件测速工具。支持顺序、随机、4 KiB、自定义块大小和队列深度，提供图形版和 Lite 版。

> [!WARNING]
> 测速会实际写入文件，仅读取模式也会先写入测试数据。请先备份重要数据，运行期间不要待机、关机或拔卡。机身存储测试仅适用于可访问 USER 的 Atmosphère sysMMC 环境。

## 界面预览

![SwitchSD Mark v1.4.1 测速界面（模拟数据）](docs/images/mark-1.4.1.png)

### microSD 实机测速对比

以下两张截图来自 v1.2.1，测试文件为 64 MiB，各测 1 轮。点击截图可查看原图。

| SDR104 模式 | DDR166 模式 |
| :---: | :---: |
| [![SDR104 实测结果](docs/images/sdr104.jpg)](docs/images/sdr104.jpg) | [![DDR166 实测结果](docs/images/ddr166.jpg)](docs/images/ddr166.jpg) |

## 下载与使用

[中文安装包](https://github.com/SABER-BLUE/SwitchSD-Mark/raw/refs/heads/main/downloads/SwitchSD-Mark-1.4.1-zh-CN.zip) · [English package](https://github.com/SABER-BLUE/SwitchSD-Mark/raw/refs/heads/main/downloads/SwitchSD-Mark-1.4.1-en.zip) · [中文说明](mark/README.md) · [English guide](mark/README-en.md)

1. 退出旧版，把安装包中的 `switch` 文件夹合并到 SD 卡根目录。在 hbmenu 打开 SwitchSD Mark 或 Lite。
2. 默认测试 microSD。按 ZR 切换存储设备，按 X 查看写入量，按 A 确认。按 B 请求停止并等待清理。
3. 按减号打开历史记录，按 ZL 保存 PNG 到 SD 卡的 `/switch/SwitchSD-Mark/screenshots/`。

测速可独立运行。显示当前 SD 协议需要兼容的 S166 驱动，工具不会切换协议。

## 1.4.1 更新

- 测速线程单独更新进度计数。界面读取进度时无需等待工作线程。
- 后台保存并校验历史记录，保存失败时保留本次成绩。
- 图形版和 Lite 版新增计时显示，区分刷盘、协议检查、清理和历史保存。存储设备忙时，百分比可能短暂停留。

已完成主机模拟和四个 NRO 的构建检查，仍需 Switch 实机验证。

## Build and test

Set `DEVKITPRO` to a devkitPro installation with devkitA64, libnx and switch-tools. Run from the project root on Linux with Python 3, GCC, pthreads, ASan and UBSan.

```sh
bash mark/tests.sh
bash mark/build.sh
python3 package.py
```

The generated font tables are included. To regenerate them, install Pillow and run `python3 glyphs.py /path/to/NotoSansSC-VF.ttf` inside `mark/`. Edit `lite_utf8.h` before regenerating `lite.h`. See [font attribution and license](mark/OFL.txt).
