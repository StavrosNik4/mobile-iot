/*
 * Turns raw motion samples into angles (all in degrees):
 *
 *   pitch    tilt forward/back   complementary filter: gyro (fast, smooth) + accelerometer (no drift)
 *   roll     tilt left/right     same filter
 *   yaw      turn around the vertical axis, from the gyro only: it drifts slowly, zero_yaw() resets it
 *   heading  compass direction from the magnetometer, tilt-compensated, 0..360
 *            (uncalibrated: nearby metal/magnets shift it)
 */
#ifndef ORIENTATION_H
#define ORIENTATION_H

#include "lsm9ds0.h"

class Orientation {
public:
    /* First sample: start the angles from the accelerometer instead of from 0. */
    void start(const MotionSample &sample);

    /* Feed a new sample; dt = seconds since the previous one. */
    void update(const MotionSample &sample, float dt);

    /* The gyro reads a small non-zero value even when still. Measured at start-up and on B1. */
    void set_gyro_bias(const float bias_dps[3]);
    void zero_yaw();

    float pitch() const { return _pitch; }
    float roll() const { return _roll; }
    float yaw() const { return _yaw; }
    float heading() const { return _heading; }

    /* Gyro rates with the bias removed (degrees/s). */
    const float *gyro_dps() const { return _gyro; }

private:
    void accel_angles(const MotionSample &s, float &pitch, float &roll) const;
    void update_heading(const MotionSample &s);

    float _bias[3] = {0, 0, 0};
    float _gyro[3] = {0, 0, 0};
    float _pitch = 0, _roll = 0, _yaw = 0, _heading = 0;
};

#endif
