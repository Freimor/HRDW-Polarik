# HRDW-Polarik
A car companion inspired by Dasai Mochi

## Firmware

First image for the LILYGO T-Display-S3 AMOLED 1.43 (ESP32-S3R8, SH8601 466x466). It draws a face on a black round panel and leans that face with the GY-91 on the pin-header SDA/SCL pair.

Pins come from the LilyGO `T-Display-S3-AMOLED-1.43-1.75` schematic and examples: display QSPI on IO11/13/14/15, clock IO12, CS IO10, reset IO17, enable IO16, at 10 MHz. Header SDA/SCL are GPIO7 and GPIO6 (nets TP_SDA and TP_SCL). GPIO43 and GPIO44 stay unused. The face is drawn straight to the panel, with brightness forced on.

Build and flash with PlatformIO from this folder:

```
pio run -t upload
pio device monitor
```

The board shows up as the Espressif USB serial port (VID 303A, PID 1001). On this machine that was COM3. Serial log lines start with `IMU` and `face`.
