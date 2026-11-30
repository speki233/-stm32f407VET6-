# Third-party notices

## STM32F4 HAL and CMSIS

The files under `third_party/stm32` are from STMicroelectronics STM32CubeF4.
Their license is reproduced in `third_party/stm32/LICENSE.md`.
The USB Host middleware is from `stm32-mw-usb-host`; its license is also in
`third_party/stm32/USB_Host/LICENSE.md`.

## Noto Sans SC

The embedded bitmap font in `assets/font24.afnt` was generated from Noto Sans
SC. Noto is licensed under the SIL Open Font License 1.1. The license text is
included in `assets/font/OFL.txt`.

## NT35510 panel initialization data

The register values in `src/nt35510_init.c` are panel power, timing, and gamma
initialization values for the ALIENTEK ATK-MD0430 4.3-inch LCD module. They are
hardware configuration data rather than application logic. Verify the module
revision against your display before production use.
