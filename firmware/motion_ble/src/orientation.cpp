/* Copied from firmware/motion/src (2026-12-20). Keep the two copies in sync if you fix something. */
#include "orientation.h"
#include <cmath>

static const float RAD_TO_DEG = 57.29578f;
static const float DEG_TO_RAD = 0.01745329f;

/* How much to trust the gyro vs the accelerometer each step (0.98 = mostly gyro).
 * Higher = smoother but slower to correct drift; lower = follows the accelerometer (jittery when moving). */
static const float GYRO_WEIGHT = 0.98f;

/* How fast the compass corrects yaw each step (100 steps/s): 0.01 = about 1 s to pull out an error.
 * Smaller than for pitch/roll because the compass is noisier while moving. */
static const float COMPASS_WEIGHT = 0.01f;

/* Gyro axis signs. Checked on the board (2026-12-17): the gyro and the accelerometer agree with +1.
 * If an angle runs the wrong way after a change, flip the axis here. */
static const float GYRO_X_SIGN = 1.0f;   // drives roll
static const float GYRO_Y_SIGN = 1.0f;   // drives pitch
static const float GYRO_Z_SIGN = 1.0f;   // drives yaw

/* Does the heading turn the same way as yaw? Checked on the first board log (2026-12-17): with the
 * magnetometer offset removed, heading and yaw moved the same way in 25 of 31 turns, so +1.
 * (Our heading grows counter-clockwise like yaw, i.e. opposite to a real compass.)
 * If yaw snaps back or "fights" while you turn after the compass calibration, flip this to -1.0f. */
static const float HEADING_TO_YAW_SIGN = 1.0f;

/* Calibration is refused if an axis changed less than this (mG): the sensor wasn't turned enough. */
static const float MIN_CAL_RANGE_MG = 300.0f;

/* Compass correction is skipped while the field strength is off by more than this (metal nearby). */
static const float FIELD_TOLERANCE = 0.25f;

/* Wraps an angle to -180..180, so 179 -> -179 is a 2 degree step, not 358. */
static float wrap180(float a)
{
    while (a > 180.0f) {
        a -= 360.0f;
    }
    while (a < -180.0f) {
        a += 360.0f;
    }
    return a;
}

void Orientation::start(const MotionSample &sample)
{
    accel_angles(sample, _pitch, _roll);
    _yaw = 0;
    update_heading(sample);
    _heading_at_zero = _heading;
}

void Orientation::update(const MotionSample &sample, float dt)
{
    // Gyro rates around the sensor's own axes (p, q, r), bias removed
    float p = GYRO_X_SIGN * (sample.gyro_dps[0] - _bias[0]);
    float q = GYRO_Y_SIGN * (sample.gyro_dps[1] - _bias[1]);
    float r = GYRO_Z_SIGN * (sample.gyro_dps[2] - _bias[2]);
    _gyro[0] = p;
    _gyro[1] = q;
    _gyro[2] = r;

    // Turn the sensor-axis rates into roll/pitch/yaw rates. When the sensor is tilted, a turn
    // around the vertical shows up on several gyro axes, so we can't just use one axis per angle
    // (that's what made yaw drift ~170 degrees in the first test). These are the standard
    // Euler-angle rate equations.
    float phi = _roll * DEG_TO_RAD;
    float theta = _pitch * DEG_TO_RAD;
    float cos_theta = cosf(theta);
    if (fabsf(cos_theta) < 0.1f) {                 // near +-90 degrees pitch the maths blows up
        cos_theta = (cos_theta < 0) ? -0.1f : 0.1f;
    }
    float roll_rate = p + (q * sinf(phi) + r * cosf(phi)) * sinf(theta) / cos_theta;
    float pitch_rate = q * cosf(phi) - r * sinf(phi);
    float yaw_rate = (q * sinf(phi) + r * cosf(phi)) / cos_theta;

    // Complementary filter: integrate the gyro (smooth, drifts), then pull a little towards the
    // accelerometer's angle (noisy, but right when held still). Written with wrap180 so that roll
    // passing 180 -> -180 (upside down) doesn't get averaged into 0.
    float acc_pitch, acc_roll;
    accel_angles(sample, acc_pitch, acc_roll);
    _pitch = wrap180(_pitch + pitch_rate * dt);
    _pitch += (1.0f - GYRO_WEIGHT) * wrap180(acc_pitch - _pitch);
    _roll = wrap180(_roll + roll_rate * dt);
    _roll += (1.0f - GYRO_WEIGHT) * wrap180(acc_roll - _roll);
    _roll = wrap180(_roll);

    // Yaw: gyro, then (once the compass is calibrated) the same trick with the compass
    _yaw = wrap180(_yaw + yaw_rate * dt);
    update_heading(sample);

    if (_mag_ok) {
        if (_rezero_heading) {                     // just calibrated: keep yaw where it is
            _heading_at_zero = wrap180(_heading - HEADING_TO_YAW_SIGN * _yaw);
            _rezero_heading = false;
        }
        bool field_ok = fabsf(_field - _mag_strength) < FIELD_TOLERANCE * _mag_strength;
        if (field_ok) {
            float compass_yaw = HEADING_TO_YAW_SIGN * wrap180(_heading - _heading_at_zero);
            _yaw = wrap180(_yaw + COMPASS_WEIGHT * wrap180(compass_yaw - _yaw));
        }
    }
}

void Orientation::set_gyro_bias(const float bias_dps[3])
{
    for (int i = 0; i < 3; i++) {
        _bias[i] = bias_dps[i];
    }
}

void Orientation::zero_yaw()
{
    _yaw = 0;
    _heading_at_zero = _heading;
}

void Orientation::start_mag_calibration()
{
    _cal_has_samples = false;
    for (int i = 0; i < 3; i++) {
        _cal_min[i] = 0;
        _cal_max[i] = 0;
    }
}

void Orientation::add_mag_calibration_sample(const MotionSample &s)
{
    for (int i = 0; i < 3; i++) {
        float v = s.mag_mgauss[i];
        if (!_cal_has_samples || v < _cal_min[i]) {
            _cal_min[i] = v;
        }
        if (!_cal_has_samples || v > _cal_max[i]) {
            _cal_max[i] = v;
        }
    }
    _cal_has_samples = true;
}

bool Orientation::finish_mag_calibration(const char **reason)
{
    if (!_cal_has_samples) {
        *reason = "no readings";
        return false;
    }
    float radius[3];
    for (int i = 0; i < 3; i++) {
        float range = _cal_max[i] - _cal_min[i];
        if (range < MIN_CAL_RANGE_MG) {
            *reason = "not turned enough (an axis changed less than 300 mG) - turn it in ALL directions";
            return false;
        }
        radius[i] = range / 2.0f;
    }
    // Hard iron: the centre of the min/max box is the constant offset to remove.
    // Soft iron (simple version): scale each axis so all three have the same size.
    float average = (radius[0] + radius[1] + radius[2]) / 3.0f;
    for (int i = 0; i < 3; i++) {
        _mag_offset[i] = (_cal_max[i] + _cal_min[i]) / 2.0f;
        _mag_scale[i] = average / radius[i];
    }
    _mag_strength = average;
    _mag_ok = true;
    _rezero_heading = true;
    return true;
}

/* Tilt from gravity alone: only correct while the sensor isn't accelerating. */
void Orientation::accel_angles(const MotionSample &s, float &pitch, float &roll) const
{
    float ax = s.acc_mg[0], ay = s.acc_mg[1], az = s.acc_mg[2];
    roll = atan2f(ay, az) * RAD_TO_DEG;
    pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;
}

/* Compass heading, corrected for tilt so it doesn't change when you only tilt the sensor. */
void Orientation::update_heading(const MotionSample &s)
{
    // Calibrated field (offset 0 / scale 1 until the compass has been calibrated)
    float mx = (s.mag_mgauss[0] - _mag_offset[0]) * _mag_scale[0];
    float my = (s.mag_mgauss[1] - _mag_offset[1]) * _mag_scale[1];
    float mz = (s.mag_mgauss[2] - _mag_offset[2]) * _mag_scale[2];
    _field = sqrtf(mx * mx + my * my + mz * mz);

    // Rotate the magnetic field back to "as if the sensor were flat"
    float p = _pitch * DEG_TO_RAD, r = _roll * DEG_TO_RAD;
    float xh = mx * cosf(p) + mz * sinf(p);
    float yh = mx * sinf(r) * sinf(p) + my * cosf(r) - mz * sinf(r) * cosf(p);

    _heading = atan2f(-yh, xh) * RAD_TO_DEG;
    if (_heading < 0) {
        _heading += 360.0f;
    }
}
