# Exlink Usolve Firmware

This repository contains the firmware for an `ESP32-S3` based multi-tool device built with `Arduino`, `LVGL`, and `PlatformIO`. The current workspace includes power control, PWM, servo control, UART/BLE/I2C/SPI helper pages, voltmeter, simple oscilloscope, frequency counter, settings, and a 2048 game.

## Project Origin

- Original author / reference project:
  [OSHWHub - gai-jin-xin Exlink multi-function debugger split stack board](https://oshwhub.com/expert/gai-jin-xin-exlink-duo-gong-neng-diao-shi-qi-fen-li-die-ban)
- Hardware page for this project:
  [OSHWHub - usolve/exlink_0603](https://oshwhub.com/usolve/exlink_0603)

## Features

- `Pin Map`: quick connector reference
- `DC POWER`: adjustable output with `11V / 5V / 3V3` presets
- `PWM OUT`: configurable PWM output
- `Servo Ctrl`: slider/button based servo control
- `UART HELPER`: USB-to-`UART0` bridge
- `I2C`: `Bridge` and `Listen` modes
- `SPI`: command mode and RAW mode bridge
- `Voltmeter`: live voltage/current/power view
- `DSO`: lightweight waveform display with `max / min / vpp`
- `BLE`: `UART / I2C Bridge / I2C Listen / SPI` backend selection
- `Frequency Counter`: input frequency display in `Hz`
- `2048`: local touch-controlled mini game
- `Settings`: persistent configuration for power presets, buzzer, log routing, and `BLE+USB` linkage
- `Device INFO`: live snapshot of build info, serial settings, log configuration, and key runtime parameters

## Toolchain

- MCU: `ESP32-S3`
- Framework: `Arduino`
- GUI: `LVGL`
- Display driver: `TFT_eSPI`
- Touch driver: `Arduino-CST816T-Library`
- Power monitor: `INA`
- Build system: `PlatformIO`

Current `platformio.ini`:

- `board = esp32-s3-devkitc-1`
- `platform = espressif32 @ 6.5.0`
- `framework = arduino`
- `board_build.arduino.partitions = my.csv`
- `board_upload.flash_size = 16MB`

## Build And Flash

### Build

```powershell
platformio run
```

### Upload

```powershell
platformio run -t upload
```

### Serial Monitor

```powershell
platformio device monitor -b 115200
```

Notes:

- Early boot logs are always sent to `UART0`.
- After UI initialization, runtime logs return to the saved log channel/level configuration. The default is `USBSerial + INFO`.
- Bridge pages temporarily mute logs and restore the saved configuration when they exit.

## Navigation

- Use the touchscreen to enter pages from the main menu.
- Most pages support swipe-right to go back.
- Long press also returns to the main menu.
- Physical keys:
  - `RIGHT`: next menu item
  - `LEFT`: previous menu item
  - `PUSH`: enter/confirm
  - long press `PUSH`: go back

## Common Connector Reference

User-facing labels follow the UI:

- Power output: `ROW1 pin1 = GND`, `ROW1 pin2 = OUT`
- Voltmeter: `ROW1 pin1 = GND`, `ROW1 pin2 = VIN`
- PWM: `ROW1 pin1 = GND`, `ROW1 pin6 = PWM`
- Servo: `ROW1 pin1 = GND`, `ROW1 pin6 = SER`
- Frequency counter: `ROW1 pin1 = GND`, `ROW1 pin6 = IN`
- DSO: `ROW1 pin1 = GND`, `ROW1 pin5 = IN`
- UART / BLE UART backend: `ROW1 pin1 = GND`, `ROW1 pin12 = RX`, `ROW1 pin13 = TX`
- I2C: `ROW1 pin1 = GND`, `ROW1 pin7 = SCL`, `ROW1 pin8 = SDA`
- SPI: `ROW1 pin1 = GND`, `ROW1 pin7 = CLK`, `ROW1 pin8 = CS`, `ROW1 pin12 = MISO`, `ROW1 pin13 = MOSI`

Be aware that several pages share the same physical pins and should not be used at the same time.

## Persistent Settings

The firmware stores the following values in `Preferences`:

- power preset raw values
- default boot preset
- PWM frequency and duty cycle
- servo angle
- buzzer percentage
- serial baud rate
- log enable/channel/level
- `BLE+USB` linkage switch

## Project Layout

```text
.
|-- src/              application logic, UI, events, 2048 game
|-- lib/              local libraries
|-- include/          headers
|-- test/             tests and experiments
|-- platformio.ini    PlatformIO config
|-- my.csv            partition table
|-- README.md         Chinese overview
|-- README.en.md      English overview
`-- 操作文档.md        detailed Chinese operation guide
```

## More Documentation

- Chinese operation guide: [`操作文档.md`](./操作文档.md)
- Chinese overview: [`README.md`](./README.md)

## Notes

- The BLE advertising name is currently `Exlink`.
- The `Device INFO` page now provides a quick on-device snapshot for field debugging.
- When using third-party serial tools, disable `DTR` and `RTS` to avoid accidental bootloader entry.
