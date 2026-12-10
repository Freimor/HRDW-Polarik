#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include "Arduino_GFX_Library.h"
#include "Arduino_SH8601.h"
#include "board_pins.h"

// GY-91 on the pin-header SDA/SCL pair (GPIO7/GPIO6): MPU at 0x68, BMP280 at 0x76.
// I2C mode needs the MPU nCS pin high. The header has no nCS wire.

static const uint8_t kMpuWhoAmI = 0x75;
static const uint8_t kMpuPwrMgmt1 = 0x6B;
static const uint8_t kMpuAccelConfig = 0x1C;
static const uint8_t kMpuConfig = 0x1A;
static const uint8_t kMpuAccelXoutH = 0x3B;

static const uint8_t kIcmBank = 0x7F;
static const uint8_t kIcmWhoAmI = 0x00;
static const uint8_t kIcmPwrMgmt1 = 0x06;
static const uint8_t kIcmAccelXoutH = 0x2D;
static const uint8_t kIcmWhoAmIValue = 0xEA;

static const uint8_t kBmpChipId = 0xD0;
static const uint8_t kBmpReset = 0xE0;
static const uint8_t kBmpCtrlMeas = 0xF4;
static const uint8_t kBmpCalib = 0x88;
static const uint8_t kBmpTempMsb = 0xFA;

enum ImuKind {
    IMU_NONE = 0,
    IMU_MPU,
    IMU_ICM20948,
};

static Arduino_DataBus *bus = new Arduino_ESP32QSPI(
    LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);

static Arduino_SH8601 *panel = new Arduino_SH8601(
    bus, LCD_RST, 0, false, LCD_WIDTH, LCD_HEIGHT);

static bool displayOk = false;
static Arduino_GFX *face = panel;
static ImuKind imuKind = IMU_NONE;
static uint8_t mpuWho = 0;
static uint8_t mpuAddr = PIN_MPU_ADDR_DEFAULT;
static uint8_t bmpAddr = PIN_BMP_ADDR_DEFAULT;
static bool bmpOk = false;
static uint8_t bmpId = 0;
static float bmpTempC = NAN;

static uint16_t digT1 = 0;
static int16_t digT2 = 0;
static int16_t digT3 = 0;

static float baseX = 0;
static float baseY = 0;
static bool baselineReady = false;
static float shownX = 0;
static float shownY = 0;

static bool i2cWrite(uint8_t addr, uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

static bool i2cRead(uint8_t addr, uint8_t reg, uint8_t *buf, size_t len) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    size_t got = Wire.requestFrom(addr, (uint8_t)len);
    if (got != len) {
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        buf[i] = Wire.read();
    }
    return true;
}

static bool i2cPresent(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;
}

static int scanI2c(const char *label) {
    Serial.printf("I2C scan %s:\n", label);
    int found = 0;
    for (uint8_t addr = 1; addr < 127; addr++) {
        if (!i2cPresent(addr)) {
            continue;
        }
        Serial.printf("  0x%02X\n", addr);
        found++;
    }
    if (found == 0) {
        Serial.println("  none");
    }
    return found;
}

static void beginImuBus() {
    pinMode(IIC_SDA, INPUT_PULLUP);
    pinMode(IIC_SCL, INPUT_PULLUP);
    Wire.begin(IIC_SDA, IIC_SCL, 100000);
    delay(20);
    scanI2c("header (SDA=GPIO7 SCL=GPIO6)");
}

// USB with no battery leaves the SY6970 in Hi-Z and the AMOLED rail collapses.
static void stabilizePmu() {
    auto update = [](uint8_t reg, uint8_t clearMask, uint8_t setMask) -> bool {
        Wire.beginTransmission(0x6A);
        Wire.write(reg);
        if (Wire.endTransmission(false) != 0) {
            return false;
        }
        if (Wire.requestFrom((uint8_t)0x6A, (uint8_t)1) != 1) {
            return false;
        }
        uint8_t value = Wire.read();
        value = (value & ~clearMask) | setMask;
        Wire.beginTransmission(0x6A);
        Wire.write(reg);
        Wire.write(value);
        return Wire.endTransmission() == 0;
    };
    bool hiz = update(0x00, 0x80, 0x00);
    bool watchdog = update(0x07, 0x30, 0x00);
    Serial.printf("PMU hiz_off=%s watchdog_off=%s\n", hiz ? "ok" : "fail", watchdog ? "ok" : "fail");
}

static bool mpuWhoIsFamily(uint8_t id) {
    return id == 0x68 || id == 0x70 || id == 0x71 || id == 0x73 || id == 0x75;
}

static bool startMpu() {
    if (i2cPresent(0x68)) {
        mpuAddr = 0x68;
    } else if (i2cPresent(0x69)) {
        mpuAddr = 0x69;
    } else {
        Serial.println("MPU 0x68/0x69 did not ACK. nCS must be high for I2C; Qwiic has no nCS pin.");
        return false;
    }
    if (!i2cRead(mpuAddr, kMpuWhoAmI, &mpuWho, 1) || !mpuWhoIsFamily(mpuWho)) {
        Serial.printf("MPU WHO_AM_I=0x%02X, not an MPU-9250/6500 id\n", mpuWho);
        return false;
    }
    i2cWrite(mpuAddr, kMpuPwrMgmt1, 0x80);
    delay(100);
    i2cWrite(mpuAddr, kMpuPwrMgmt1, 0x01);
    i2cWrite(mpuAddr, kMpuAccelConfig, 0x00);
    i2cWrite(mpuAddr, kMpuConfig, 0x03);
    delay(20);
    imuKind = IMU_MPU;
    Serial.printf("MPU WHO_AM_I=0x%02X\n", mpuWho);
    return true;
}

static bool startIcm() {
    uint8_t id = 0;
    if (!i2cWrite(mpuAddr, kIcmBank, 0x00)) {
        return false;
    }
    if (!i2cRead(mpuAddr, kIcmWhoAmI, &id, 1) || id != kIcmWhoAmIValue) {
        return false;
    }
    mpuWho = id;
    i2cWrite(mpuAddr, kIcmPwrMgmt1, 0x01);
    i2cWrite(mpuAddr, kIcmBank, 0x20);
    i2cWrite(mpuAddr, 0x14, 0x01);
    i2cWrite(mpuAddr, kIcmBank, 0x00);
    imuKind = IMU_ICM20948;
    Serial.println("MPU address answered as ICM-20948 (WHO_AM_I=0xEA)");
    return true;
}

static bool readAccel(int16_t &ax, int16_t &ay, int16_t &az) {
    uint8_t raw[6];
    uint8_t reg = (imuKind == IMU_ICM20948) ? kIcmAccelXoutH : kMpuAccelXoutH;
    if (!i2cRead(mpuAddr, reg, raw, sizeof(raw))) {
        return false;
    }
    ax = (int16_t)((raw[0] << 8) | raw[1]);
    ay = (int16_t)((raw[2] << 8) | raw[3]);
    az = (int16_t)((raw[4] << 8) | raw[5]);
    return true;
}

static bool startBmp() {
    if (i2cPresent(0x76)) {
        bmpAddr = 0x76;
    } else if (i2cPresent(0x77)) {
        bmpAddr = 0x77;
    } else {
        Serial.println("BMP280 0x76/0x77 did not ACK");
        return false;
    }
    if (!i2cRead(bmpAddr, kBmpChipId, &bmpId, 1)) {
        Serial.println("BMP280 chip id read failed");
        return false;
    }
    Serial.printf("BMP chip id=0x%02X\n", bmpId);
    if (bmpId != 0x58 && bmpId != 0x60) {
        return false;
    }
    uint8_t cal[6];
    if (!i2cRead(bmpAddr, kBmpCalib, cal, sizeof(cal))) {
        return false;
    }
    digT1 = (uint16_t)(cal[0] | (cal[1] << 8));
    digT2 = (int16_t)(cal[2] | (cal[3] << 8));
    digT3 = (int16_t)(cal[4] | (cal[5] << 8));
    i2cWrite(bmpAddr, kBmpReset, 0xB6);
    delay(10);
    // x1 temperature, x1 pressure, normal mode.
    if (!i2cWrite(bmpAddr, kBmpCtrlMeas, 0x27)) {
        return false;
    }
    bmpOk = true;
    return true;
}

static void readBmpTemp() {
    if (!bmpOk) {
        return;
    }
    uint8_t raw[3];
    if (!i2cRead(bmpAddr, kBmpTempMsb, raw, sizeof(raw))) {
        return;
    }
    int32_t adc = (int32_t)((raw[0] << 12) | (raw[1] << 4) | (raw[2] >> 4));
    int32_t var1 = ((((adc >> 3) - ((int32_t)digT1 << 1))) * (int32_t)digT2) >> 11;
    int32_t diff = (adc >> 4) - (int32_t)digT1;
    int32_t var2 = (((diff * diff) >> 12) * (int32_t)digT3) >> 14;
    int32_t tFine = var1 + var2;
    bmpTempC = ((tFine * 5 + 128) >> 8) / 100.0f;
}

static void drawFace(int ox, int oy, float tilt, bool blink) {
    const int cx = LCD_WIDTH / 2 + ox;
    const int cy = LCD_HEIGHT / 2 + oy;
    const uint16_t paper = 0xFFFF;
    const uint16_t ink = 0x0000;

    face->fillScreen(ink);
    face->fillCircle(cx, cy, 158, paper);

    float c = cosf(tilt);
    float s = sinf(tilt);
    const float eyeX = 62;
    const float eyeY = -28;
    int lx = cx + (int)(-eyeX * c - eyeY * s);
    int ly = cy + (int)(-eyeX * s + eyeY * c);
    int rx = cx + (int)(eyeX * c - eyeY * s);
    int ry = cy + (int)(eyeX * s + eyeY * c);

    if (blink) {
        face->fillRoundRect(lx - 28, ly - 8, 56, 16, 8, ink);
        face->fillRoundRect(rx - 28, ry - 8, 56, 16, 8, ink);
    } else {
        face->fillCircle(lx, ly, 30, ink);
        face->fillCircle(rx, ry, 30, ink);
        int px = (int)(shownX * 0.18f);
        int py = (int)(shownY * 0.18f);
        px = constrain(px, -10, 10);
        py = constrain(py, -10, 10);
        face->fillCircle(lx + px, ly + py, 13, paper);
        face->fillCircle(rx + px, ry + py, 13, paper);
    }

    float mx = 0;
    float my = 58;
    int mouthX = cx + (int)(mx * c - my * s);
    int mouthY = cy + (int)(mx * s + my * c);
    face->fillRoundRect(mouthX - 42, mouthY - 12, 84, 24, 12, ink);
}

static void setupDisplay() {
    pinMode(LCD_EN, OUTPUT);
    digitalWrite(LCD_EN, HIGH);
    delay(20);

    // 10 MHz. The library default is 80 MHz, which this SH8601 ignores, so the
    // glass stays black even when begin() returns true.
    displayOk = panel->begin(10000000);
    panel->displayOn();
    delay(20);
    panel->Display_Brightness(255);
    panel->SetContrast(SH8601_ContrastOff);
    Serial.printf("Display begin=%s qspi=10MHz brightness=255 direct=1\n", displayOk ? "ok" : "fail");

    face = panel;
    face->fillScreen(0xFFFF);
    delay(200);
}

static void setupImu() {
    beginImuBus();
    stabilizePmu();
    if (!startMpu()) {
        startIcm();
    }
    startBmp();
    Serial.printf("IMU mpu=%s who=0x%02X bmp=%s id=0x%02X\n",
                  imuKind == IMU_NONE ? "fail" : "ok",
                  mpuWho,
                  bmpOk ? "ok" : "fail",
                  bmpId);
}

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("Polarik face boot");
    setupImu();
    setupDisplay();
    drawFace(0, 0, 0, false);
}

void loop() {
    int16_t ax = 0;
    int16_t ay = 0;
    int16_t az = 0;
    bool accelOk = (imuKind != IMU_NONE) && readAccel(ax, ay, az);

    float lat = 0;
    float lon = 0;
    if (accelOk) {
        const float lsbPerG = 16384.0f;
        float gx = ax / lsbPerG;
        float gy = ay / lsbPerG;
        if (!baselineReady) {
            baseX = gx;
            baseY = gy;
            baselineReady = true;
        } else {
            baseX += (gx - baseX) * 0.02f;
            baseY += (gy - baseY) * 0.02f;
        }
        // X is lateral (turn), Y is longitudinal (gas / brake).
        lat = constrain(gx - baseX, -1.2f, 1.2f);
        lon = constrain(gy - baseY, -1.2f, 1.2f);
    }

    float targetX = lat * 56.0f;
    float targetY = lon * 56.0f;
    shownX += (targetX - shownX) * 0.35f;
    shownY += (targetY - shownY) * 0.35f;
    float tilt = constrain(lat * 0.55f, -0.6f, 0.6f);

    uint32_t phase = millis() % 4200;
    bool blink = phase < 140;
    drawFace((int)shownX, (int)shownY, tilt, blink);

    static uint32_t lastLog = 0;
    if (millis() - lastLog > 500) {
        lastLog = millis();
        readBmpTemp();
        Serial.printf("face dx=%d dy=%d ax=%d ay=%d az=%d bmp=%.1fC mpu=%s bmpok=%s\n",
                      (int)shownX, (int)shownY, ax, ay, az,
                      bmpTempC, imuKind == IMU_NONE ? "fail" : "ok",
                      bmpOk ? "ok" : "fail");
    }
}
