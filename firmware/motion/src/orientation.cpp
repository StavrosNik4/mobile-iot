#include "orientation.h"
#include <cmath>

static const float RAD_TO_DEG = 57.29578f;
static const float DEG_TO_RAD = 0.01745329f;

/* How much to trust the gyro vs the accelerometer each step (0.98 = mostly gyro).
 * Higher = smoother but slower to correct drift; lower = follows the accelerometer (jittery when moving). */
static const float GYRO_WEIGHT = 0.98f;

/* If tilting the sensor shows an angle going the wrong way, flip its sign here (1.0f or -1.0f).
 * Check with the movement checklist in README.md. */
static const float PITCH_RATE_SIGN = 1.0f;   // gyro Y drives pitch
static const float ROLL_RATE_SIGN  = 1.0f;   // gyro X drives roll
static const float YAW_RATE_SIGN   = 1.0f;   // gyro Z drives yaw

void Orientation::start(const MotionSample &sample)
{
    accel_angles(sample, _pitch, _roll);
    _yaw = 0;
    update_heading(sample);
}

void Orientation::update(const MotionSample &sample, float dt)
{
    for (int i = 0; i < 3; i++) {
        _gyro[i] = sample.gyro_dps[i] - _bias[i];
    }

    float acc_pitch, acc_roll;
    accel_angles(sample, acc_pitch, acc_roll);

    // Complementary filter: integrate the gyro (smooth, but drifts) and pull it gently
    // towards the accelerometer's angle (noisy, but always right when held still).
    _pitch = GYRO_WEIGHT * (_pitch + PITCH_RATE_SIGN * _gyro[1] * dt) + (1.0f - GYRO_WEIGHT) * acc_pitch;
    _roll  = GYRO_WEIGHT * (_roll  + ROLL_RATE_SIGN  * _gyro[0] * dt) + (1.0f - GYRO_WEIGHT) * acc_roll;

    // Yaw: nothing to correct it against (gravity is vertical), so it's the gyro alone.
    _yaw += YAW_RATE_SIGN * _gyro[2] * dt;
    if (_yaw > 180.0f) {
        _yaw -= 360.0f;
    } else if (_yaw < -180.0f) {
        _yaw += 360.0f;
    }

    update_heading(sample);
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
    float p = _pitch * DEG_TO_RAD, r = _roll * DEG_TO_RAD;
    float mx = s.mag_mgauss[0], my = s.mag_mgauss[1], mz = s.mag_mgauss[2];

    // Rotate the magnetic field back to "as if the sensor were flat"
    float xh = mx * cosf(p) + mz * sinf(p);
    float yh = mx * sinf(r) * sinf(p) + my * cosf(r) - mz * sinf(r) * cosf(p);

    _heading = atan2f(-yh, xh) * RAD_TO_DEG;
    if (_heading < 0) {
        _heading += 360.0f;
    }
}
