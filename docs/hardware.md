# 硬件适配说明

本项目按正点原子探索者 V3（ATK-DNF407 V3.2）的板级连接编写。

## MCU

- STM32F407ZGT6，LQFP144
- 1 MB 内部 Flash
- 192 KB SRAM（工程链接 128 KB AHB SRAM，保留 64 KB CCMRAM）
- 外部 8 MHz 晶振，系统时钟配置为 168 MHz

## 4.3 寸 TFTLCD

LCD 使用 FSMC Bank1 NE4、16 位异步总线。命令/数据选择使用 A6。

| 信号 | STM32 引脚 |
| --- | --- |
| FSMC_NE4 / CS | PG12 |
| FSMC_A6 / RS | PF12 |
| FSMC_NWE / WR | PD5 |
| FSMC_NOE / RD | PD4 |
| LCD_D0 ~ D15 | PD14, PD15, PD0, PD1, PE7 ~ PE15, PD8 ~ PD10 |
| LCD_BL | PB15 |
| LCD_RST | 与开发板 RESET 共线 |

固件默认驱动 800x480、RGB565、NT35510 的 MCU 屏。显示方向为横屏，
扫描方向配置为从左到右、从上到下。

## 触摸

| 信号 | STM32 引脚 |
| --- | --- |
| I2C_SCL | PB0 |
| I2C_SDA | PF11 |
| INT | PB1 |
| RESET | PC13 |

触摸驱动会检测 GT9147、GT911 及使用同类寄存器的 GT9xx 控制器。现有代码不包含
电阻式 XPT2046 的四点校准；如果你的屏幕是电阻屏，阅读器仍可完全使用四个板载按键。

## TF 卡

TF 卡采用 SDIO 4 位模式：

- D0：PC8
- D1：PC9
- D2：PC10
- D3：PC11
- CLK：PC12
- CMD：PD2

只实现 FAT32 只读访问。`/books` 目录下直接存放 `.txt` 文件，不递归扫描子目录。

## USB Host / U 盘

USB 使用 STM32F407 的 OTG FS Host：

- USB_DM：PA11，AF10
- USB_DP：PA12，AF10
- USB_HOST 电源控制：PA15，高电平开启
- 板上接口：USB_HOST USB-A
- 板上选择：P5 必须接 USB，不能接 CAN
- 调试：必须使用 SWD；PA15 已用作 U 盘 VBUS 使能

固件通过 USB Host MSC 读取 U 盘的 512 字节扇区，再复用同一 FAT32 解析器。
U 盘和 TF 卡是两个独立的 FAT32 卷，可以同时挂载。USB 枚举、插入和拔出均在主循环
中轮询处理。

## 按键

| 按键 | 引脚 | 有效电平 |
| --- | --- | --- |
| KEY0 | PE4 | 低 |
| KEY1 | PE3 | 低 |
| KEY2 | PE2 | 低 |
| KEY_UP | PA0 | 高 |

## 内部 Flash 布局

| 范围 | 用途 |
| --- | --- |
| 0x08000000 - 0x080DFFFF | 固件，最多 896 KB |
| 0x080E0000 - 0x080FFFFF | 阅读设置，使用扇区 11 |

设置区保存最近一本书、页码、字号、主题和最多 8 条书签。擦写操作只在阅读位置稳定
约 4 秒后执行，避免每次翻页都写 Flash。
