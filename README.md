# HRDW-Polarik
A car companion inspired by Dasai Mochi

## Firmware

First image for the LILYGO T-Display-S3 AMOLED 1.43 (ESP32-S3R8, SH8601 466x466). It draws a face on a black round panel and leans that face with the GY-91 on the pin-header SDA/SCL pair.

Pins come from the LilyGO `T-Display-S3-AMOLED-1.43-1.75` schematic and the DO0143FAT01 SH8601 example: QSPI on IO11/13/14/15, clock IO12, CS IO10, reset IO17, enable IO16, at 8 MHz. Pixel format is 16-bit `0x05`, MADCTL is `0x00`, and the column offset is 0. The current image fills the GRAM with solid white, then raises brightness to 255. Header SDA/SCL are GPIO7 and GPIO6. GPIO43 and GPIO44 stay unused.

Build and flash with PlatformIO from this folder:

```
pio run -t upload
pio device monitor
```

The board shows up as the Espressif USB serial port (VID 303A, PID 1001). On this machine that was COM3. Serial log lines start with `IMU` and `face`.
