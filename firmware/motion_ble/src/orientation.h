/* Copied from firmware/motion/src (2026-12-20). Keep the two copies in sync if you fix something. */
/*
 * Turns raw motion samples into angles (all in degrees):
 *
 *   pitch    tilt forward/back   complementary filter: gyro (fast, smooth) + accelerometer (no drift)
 *   roll     tilt left/right     same filter
 *   yaw      turn around the vertical axis: gyro, tilt-corrected; once the compass is calibrated
 *            it is also pulled towards the compass, so it stops drifting. zero_yaw() resets it.
 *   heading  compass direction from the magnetometer, tilt-compensated, 0..360
 *            (only meaningful after the compass calibration: long press on B1)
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

    /* yaw = 0 from now on (and remember the current compass direction as "0"). */
    void zero_yaw();

    /* ---- Compass (magnetometer) calibration ----
     * Nearby metal and the board itself add a constant magnetic offset ("hard iron") and
     * squash the readings a bit ("soft iron"). Turning the sensor in all directions while
     * recording the min/max of each axis gives the centre (offset) and size (scale). */
    void start_mag_calibration();
    void add_mag_calibration_sample(const MotionSample &sample);
    /* Returns false (and why) if the sensor wasn't turned enough to trust the result. */
    bool finish_mag_calibration(const char **reason);
    bool mag_calibrated() const { return _mag_ok; }
    float mag_offset(int axis) const { return _mag_offset[axis]; }
    float mag_scale(int axis) const { return _mag_scale[axis]; }
    float mag_strength() const { return _mag_strength; }        // expected field strength (mG)
    float mag_cal_range(int axis) const { return _cal_max[axis] - _cal_min[axis]; }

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

    // compass calibration
    float _cal_min[3] = {0, 0, 0}, _cal_max[3] = {0, 0, 0};
    bool _cal_has_samples = false;
    float _mag_offset[3] = {0, 0, 0};
    float _mag_scale[3] = {1, 1, 1};
    float _mag_strength = 0;
    float _field = 0;                 // strength of the latest corrected reading (mG)
    bool _mag_ok = false;
    float _heading_at_zero = 0;       // compass direction that counts as yaw = 0
    bool _rezero_heading = false;     // set after a calibration: re-align yaw and compass
};

#endif
