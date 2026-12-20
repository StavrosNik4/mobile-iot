/* Copied from firmware/motion/src (2026-12-20). Keep the two copies in sync if you fix something. */
#include "lsm9ds0.h"

/* I2C addresses. Mbed wants the 8-bit form: the datasheet's 7-bit address shifted left. */
static const int ADDR_XM = 0x1D << 1;   // accelerometer + magnetometer
static const int ADDR_G  = 0x6B << 1;   // gyroscope

/* Registers (LSM9DS0 datasheet) */
static const char WHO_AM_I     = 0x0F;  // same register number on both chips
static const char CTRL_REG1_XM = 0x20;
static const char CTRL_REG2_XM = 0x21;
static const char CTRL_REG5_XM = 0x24;
static const char CTRL_REG6_XM = 0x25;
static const char CTRL_REG7_XM = 0x26;
static const char OUT_X_L_A    = 0x28;  // accelerometer X/Y/Z, 6 bytes
static const char OUT_X_L_M    = 0x08;  // magnetometer X/Y/Z, 6 bytes
static const char CTRL_REG1_G  = 0x20;
static const char CTRL_REG4_G  = 0x23;
static const char OUT_X_L_G    = 0x28;  // gyroscope X/Y/Z, 6 bytes

/* Scales for the ranges chosen in begin() */
static const float ACC_MG_PER_COUNT     = 0.122f;   // +-4 g
static const float GYRO_DPS_PER_COUNT   = 0.07f;    // +-2000 degrees/s
static const float MAG_MGAUSS_PER_COUNT = 0.16f;    // +-4 gauss

Lsm9ds0::Lsm9ds0(PinName sda, PinName scl) : _i2c(sda, scl)
{
    _i2c.frequency(400000);                 // fast mode: three 6-byte reads take < 1 ms
}

bool Lsm9ds0::begin()
{
    char id_xm = 0, id_g = 0;
    bool ok_xm = read_regs(ADDR_XM, WHO_AM_I, &id_xm, 1);
    bool ok_g = read_regs(ADDR_G, WHO_AM_I, &id_g, 1);
    printf("LSM9DS0 WHO_AM_I: XM=0x%02X (want 0x49)%s, G=0x%02X (want 0xD4)%s\r\n",
           id_xm, ok_xm ? "" : " [no answer]", id_g, ok_g ? "" : " [no answer]");
    if (id_xm != 0x49 || id_g != 0xD4) {
        return false;
    }

    // Accelerometer: 100 Hz, block data update (high/low bytes always from the same sample), X/Y/Z on
    // and +-4 g, because shaking a hand controller easily goes past 2 g.
    // Magnetometer: high resolution, 50 Hz, +-4 gauss, continuous measuring.
    // Gyroscope: on, 95 Hz, X/Y/Z on, +-2000 degrees/s (shaking reached 449 deg/s, close to the +-500 limit), block data update.
    return write_reg(ADDR_XM, CTRL_REG1_XM, 0x6F)
        && write_reg(ADDR_XM, CTRL_REG2_XM, 0x08)
        && write_reg(ADDR_XM, CTRL_REG5_XM, 0xF0)
        && write_reg(ADDR_XM, CTRL_REG6_XM, 0x20)
        && write_reg(ADDR_XM, CTRL_REG7_XM, 0x00)
        && write_reg(ADDR_G, CTRL_REG1_G, 0x0F)
        && write_reg(ADDR_G, CTRL_REG4_G, 0xA0);
}

bool Lsm9ds0::read(MotionSample &sample)
{
    return read_xyz(ADDR_XM, OUT_X_L_A, ACC_MG_PER_COUNT, sample.acc_mg)
        && read_xyz(ADDR_G, OUT_X_L_G, GYRO_DPS_PER_COUNT, sample.gyro_dps)
        && read_xyz(ADDR_XM, OUT_X_L_M, MAG_MGAUSS_PER_COUNT, sample.mag_mgauss);
}

bool Lsm9ds0::write_reg(int addr, char reg, char value)
{
    char buf[2] = {reg, value};
    return _i2c.write(addr, buf, 2) == 0;
}

bool Lsm9ds0::read_regs(int addr, char reg, char *data, int len)
{
    if (len > 1) {
        reg |= 0x80;                        // bit 7 set = auto-increment through the registers
    }
    if (_i2c.write(addr, &reg, 1, true) != 0) {   // true = repeated start (no stop in between)
        return false;
    }
    return _i2c.read(addr, data, len) == 0;
}

/* Reads X, Y, Z (6 bytes, little-endian: low byte first) and scales them. */
bool Lsm9ds0::read_xyz(int addr, char reg, float scale, float out[3])
{
    char d[6];
    if (!read_regs(addr, reg, d, 6)) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        int16_t raw = (int16_t)((d[2 * i + 1] << 8) | (uint8_t)d[2 * i]);
        out[i] = raw * scale;
    }
    return true;
}
