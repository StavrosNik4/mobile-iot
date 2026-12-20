/* Copied from firmware/motion/src (2026-12-20). Keep the two copies in sync if you fix something. */
/*
 * Driver for the LSM9DS0 9-axis motion sensor (Adafruit FLORA board), over I2C.
 *
 * The chip is two I2C devices in one package:
 *   XM (accelerometer + magnetometer)  at 0x1D
 *   G  (gyroscope)                     at 0x6B
 *
 * Wiring: 3V -> 3V3 (never 5V), GND -> GND, SDA -> D14, SCL -> D15.
 */
#ifndef LSM9DS0_H
#define LSM9DS0_H

#include "mbed.h"

/* One reading of all three sensors, already scaled to real units. */
struct MotionSample {
    float acc_mg[3];       // acceleration in milli-g (lying flat: z is about +-1000)
    float gyro_dps[3];     // rotation speed in degrees per second
    float mag_mgauss[3];   // magnetic field in milli-gauss (Earth: a few hundred)
};

class Lsm9ds0 {
public:
    Lsm9ds0(PinName sda = I2C_SDA, PinName scl = I2C_SCL);

    /* Checks that both chips answer (WHO_AM_I) and switches the sensors on.
     * Prints what it finds. Returns false if the sensor isn't found. */
    bool begin();

    /* Reads accelerometer, gyroscope and magnetometer. Returns false on an I2C error. */
    bool read(MotionSample &sample);

private:
    bool write_reg(int addr, char reg, char value);
    bool read_regs(int addr, char reg, char *data, int len);
    bool read_xyz(int addr, char reg, float scale, float out[3]);

    I2C _i2c;
};

#endif
