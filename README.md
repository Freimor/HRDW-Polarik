# HRDW-Polarik
A car companion inspired by Dasai Mochi

## Firmware

First image for the LILYGO T-Display-S3 AMOLED (ESP32-S3R8, 466x466). The panel is the CO5300 selected by LilyGO as H0175Y003AM. It draws a simple face on a black round panel. The GY-91 stays on the pin-header SDA/SCL pair.

Pins come from the LilyGO `T-Display-S3-AMOLED-1.43-1.75` schematic and `examples/GFX/GFX.ino`: QSPI on IO11/13/14/15, clock IO12, CS IO10, reset IO17, enable IO16, at 8 MHz. The display class is that example's `Arduino_CO5300` from LilyGO's vendored GFX library, with a column offset of 6. Startup follows the example through a full-screen white fill and the brightness ramp from 0 to 255 with a 3 ms step, then draws the face. Header SDA/SCL are GPIO7 and GPIO6. GPIO43 and GPIO44 stay unused.

Build and flash with PlatformIO from this folder:

```
pio run -t upload
pio device monitor
```

The board shows up as the Espressif USB serial port (VID 303A, PID 1001). On this machine that was COM3. Serial log lines start with `PMU` and `face`.
