#pragma once

// Pinout from LilyGO T-Display-S3-AMOLED-1.43-1.75 examples, not from the
// older T-Display-S3 boards that bit-bang I2C on the UART pads.
//
// Display and I2C: examples/GFX/GFX.ino plus libraries/Mylibrary/pin_config.h
// and the README "PinOverview" table (SDIO0..EN, IIC_SDA, IIC_SCL).
// The glass answered the H0175Y003AM CO5300 init (column offset 6), not
// the DO0143FAT01 SH8601 init. Resolution stays 466x466.
//
// The pin header silkscreen SDA/SCL are the schematic nets TP_SDA and TP_SCL.
// Those are GPIO7 and GPIO6, the same wires as touch, the SY6970, and the
// PCF8563. The Qwiic wafer is a different connector (U0TXD/U0RXD).
// GPIO43 and GPIO44 are not used.

#define LCD_SDIO0 11
#define LCD_SDIO1 13
#define LCD_SDIO2 14
#define LCD_SDIO3 15
#define LCD_SCLK 12
#define LCD_CS 10
#define LCD_RST 17
#define LCD_EN 16

#define LCD_WIDTH 466
#define LCD_HEIGHT 466

#define IIC_SDA 7
#define IIC_SCL 6

#define PIN_MPU_ADDR_DEFAULT 0x68
#define PIN_BMP_ADDR_DEFAULT 0x76
