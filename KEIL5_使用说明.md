# Keil MDK 5 导入说明

1. 安装 `Keil.STM32F4xx_DFP` 设备支持包。
2. 安装 ARM Compiler 5（工程默认使用 V5.06 update 7）或其他兼容的 ARM Compiler。
3. 双击打开 `MDK-ARM\reader-keil5.uvprojx`。
4. 在 Options for Target -> Debug 中选择实际使用的 ST-Link 或 CMSIS-DAP。
5. 编译后固件输出到 `MDK-ARM\Objects\reader-firmware.axf` 和 `.hex`。

工程已经把 HAL、CMSIS、USB Host、字库和全部应用源码放进本文件夹，不需要再从
正点原子例程中复制文件。

如果较旧版本的 Keil 5 对当前上级目录名“阅读器”中的中文报路径错误，请把
`reader-firmware-keil5` 整个文件夹复制到纯英文路径，例如：

```text
C:\STM32Projects\reader-firmware-keil5
```

工程内部全部使用相对路径，复制后可以直接打开，不需要重新添加文件。

## 重要配置

- MCU：STM32F407ZGTx
- HSE：8 MHz
- 系统时钟：168 MHz
- 程序 Flash：`0x08000000 - 0x080DFFFF`
- 设置保存扇区：`0x080E0000 - 0x080FFFFF`
- MicroLIB：开启
- Heap：16 KB
- Stack：8 KB

不要开启“Use Memory Layout from Target Dialog”，工程使用
`MDK-ARM\STM32F407ZGTx_FLASH.sct`。这样可以保留最后一个 128 KB 扇区用于保存阅读进度。

## 界面源码编码

Keil 工程中的中文字符串已转换成 UTF-8 八进制字节转义，避免 ARM Compiler 5 将
UTF-8 中文源码误判为非法多字节字符。运行时显示效果与另一份 GCC 工程完全一致。

## 烧录

使用 SWD 下载，建议不要在下载设置中执行全片擦除，否则会清除阅读进度和书签。
P5 跳线使用 U 盘时必须选择 USB。
