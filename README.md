# Explorer V3 电子阅读器固件

面向正点原子探索者 V3（STM32F407ZGT6）和 4.3 寸 MCU 接口 TFTLCD 的阅读器固件。

本目录是 **Keil MDK 5 导入版**。双击
`MDK-ARM\reader-keil5.uvprojx` 即可打开完整工程。

## 已实现功能

- 800x480 横屏阅读界面，内置 Noto Sans SC 中英文字库（GB2312 常用字）
- 同时挂载 TF 卡和 U 盘，合并显示两个 `/books` 书架并标注来源
- U 盘支持热插拔，TF 卡和 U 盘可单独使用或同时使用
- UTF-8 与 GB2312/GBK 文本自动识别
- 中文/英文混排、自动换行、分页
- 上一页、下一页、长按连续翻页
- 书架浏览与最近阅读自动恢复
- 字号切换、纸张/夜间主题
- 单书书签
- GT9147/GT911 电容触摸（若屏幕模块带有该触摸芯片）
- 板载 KEY0/KEY1/KEY2/KEY_UP 完整操作
- 阅读进度和设置保存到 MCU 内部 Flash

## 对屏幕模块的要求

该工程适用于探索者 V3 的 34Pin **MCU 屏**接口，默认屏幕为：

- 4.3 寸、800x480、RGB565
- LCD 控制器：NT35510（正点原子 ATK-MD0430 系列）
- 触摸：GT9147 或 GT911（可选）

如果你使用的 4.3 寸模块属于 RGB 裸屏（ATK-MD0430R），它不能直接插在探索者 V3
的 MCU 屏接口上，需要 LTDC 开发板或 RGB 转 MCU 控制板。

4.3 寸屏背光电流较大。按探索者 V3 手册建议，调试时使用 DC6V~15V 独立电源，
不要只依赖单个 USB 口供电。下载和调试请使用 SWD，不要使用会占用 SPI Flash
信号的 JTAG 模式。

## 书库准备

1. 使用 **FAT32** 格式化 TF 卡或 U 盘。
2. 在根目录建立 `books` 文件夹。
3. 将 `.txt` 文件放入 `books`。

可直接把 [sd_card](sd_card) 中的内容复制到任意一个介质。文本编码可为：

- UTF-8（推荐，可有 BOM）
- GB2312 / GBK

不支持 exFAT、NTFS、GPT 或非 MBR 分区。

### 使用 U 盘

1. U 盘插入开发板侧面的 **USB_HOST** USB-A 接口。
2. 板上 **P5** 跳线必须选择 **USB**，不能留在 CAN 位置。
3. U 盘文件系统必须是 FAT32，目录结构同样是 `/books/*.txt`。
4. USB_UART 接口仍可用于供电和串口调试；U 盘工作期间不要同时把电脑接到
   USB_SLAVE 接口。

本固件启动时会初始化 USB Host，因此即使当前只插 TF 卡，P5 也应保持在 USB 位置。

固件会把 TF 卡和 U 盘中的书合并到同一个书架，书名右侧显示 `TF` 或 `USB`。
阅读进度和书签也会记录介质来源，避免两个介质中簇号相同的书互相串页。

固件内置常用简体中文 6763 字。生僻字、繁体字和 GBK 扩展区字符会显示为方框。
如果要转换文本编码，可运行：

```powershell
python tools/prepare_books.py .\sd_card\books
```

## 使用 Keil MDK 5 编译

1. 安装 `Keil.STM32F4xx_DFP` 设备包。
2. 安装 ARM Compiler 5.06 或兼容版本。
3. 打开 `MDK-ARM\reader-keil5.uvprojx`。
4. 在 Options for Target -> Debug 中选择 ST-Link 或 CMSIS-DAP。
5. 按 F7 编译，按 F8 下载。

编译输出位于：

- `MDK-ARM\Objects\reader-firmware.axf`
- `MDK-ARM\Objects\reader-firmware.hex`

工程已包含 HAL、CMSIS、USB Host、字库二进制数据和全部应用源码，不需要再手工
添加正点原子例程文件。详细说明见 [KEIL5_使用说明.md](KEIL5_使用说明.md)。

默认使用 ARM Compiler 5.06。所有中文字符串已经转成 UTF-8 字节转义，可避免
ARMCC 5 的源码编码错误。

串口调试口为 USART1（PA9/PA10，115200 8N1）。板上的 P10 跳线需要接通 CH340
和 PA9/PA10。

## 按键

| 界面 | KEY0 | KEY1 | KEY2 | KEY_UP |
| --- | --- | --- | --- | --- |
| 书架 | 向上 | 向下 | 打开 | 重新扫描 |
| 阅读 | 上一页 | 下一页 | 菜单 | 返回书架 |
| 菜单 | 上一项 | 下一项 | 确认 | 关闭菜单 |

长按 KEY0/KEY1 可以连续翻页。电容屏阅读界面也支持：

- 点击左侧 30%：上一页
- 点击右侧 30%：下一页
- 点击中间：打开菜单

## 工程结构

- `MDK-ARM/reader-keil5.uvprojx`：Keil MDK 5 工程
- `MDK-ARM/STM32F407ZGTx_FLASH.sct`：Keil 分散加载文件
- `src/board.c`：时钟、串口、底层延时
- `src/lcd.c`：FSMC、NT35510、绘图与文字
- `src/sdio_disk.c`：SDIO 卡初始化与块读取
- `src/usb_storage.c`：USB Host Mass Storage 枚举和块读取
- `src/usbh_conf.c`：STM32 OTG FS Host、U 盘供电和中断
- `src/fat32.c`：只读 FAT32 与长文件名解析
- `src/reader.c`：文本识别、排版和分页
- `src/ui.c`：书架、阅读和菜单界面
- `src/settings.c`：断点、主题、字号和书签持久化
- `tools/build_font.py`：从 TrueType 字体生成固件字库

另一份 `reader-firmware` 是 GNU Arm Embedded 工具链版本，两份程序功能相同。

当前版本只读取纯文本，不解析 PDF、EPUB 或 DRM 内容。

单本书最多建立 8192 页索引，书架一次最多显示 64 个 `books` 顶层目录中的 TXT 文件。
