/*
 * Motion-controller prototype: NUCLEO-F401RE + Adafruit FLORA LSM9DS0, Mbed OS 6.
 *
 * Reads the accelerometer, gyroscope and magnetometer 100 times a second, computes
 * pitch / roll / yaw / compass heading, and prints everything 25 times a second
 * on the serial console (115200 baud):   ./flash.sh motion -m
 * The Python viewer (firmware/motion/viewer/) reads the same lines.
 *
 * Blue button B1:
 *   short press (< 1 s)   re-measure the gyro bias (keep the sensor still) and set yaw back to 0
 *   hold >= 2 s, release  compass calibration: turn the sensor in ALL directions for 15 s
 *                         (LD2 lights up at 2 s to say "release now")
 *
 * Files: lsm9ds0.*     the sensor driver (I2C registers)
 *        orientation.* the angle maths (complementary filter, compass heading + calibration)
 *        main.cpp      start-up, calibrations, the loop and printing
 * Wiring and test steps: firmware/motion/README.md
 */

#include "mbed.h"
#include "lsm9ds0.h"
#include "orientation.h"
#include <cmath>
#include <cstring>

using namespace std::chrono;
using namespace std::literals::chrono_literals;   // OK here: this project is Mbed OS 6

static const int LOOP_MS = 10;                    // sample + filter every 10 ms (100 Hz)
static const int PRINT_EVERY = 4;                 // print every 4th loop (25 lines/s)
static const int GYRO_CAL_SAMPLES = 200;          // 200 x 10 ms = 2 s
static const auto COMPASS_CAL_TIME = 15s;
static const int LONG_PRESS_MS = 2000;
static const int SHORT_PRESS_MAX_MS = 1000;

static DigitalOut led(LED1);                      // LD2: on = calibrating gyro, blinking = compass cal
static InterruptIn button(BUTTON1);               // B1, the blue button (reads 0 while pressed)
static Timer press_timer;                         // measures how long B1 is held
static volatile bool short_press = false;
static volatile bool long_press = false;

static Lsm9ds0 imu;                               // SDA = D14, SCL = D15
static Orientation orientation;

/* Interrupt context: only measure and set flags, the main loop does the work. */
static void on_button_down()
{
    press_timer.reset();
    press_timer.start();
}

static void on_button_up()
{
    press_timer.stop();
    int held_ms = (int)duration_cast<milliseconds>(press_timer.elapsed_time()).count();
    if (held_ms >= LONG_PRESS_MS) {
        long_press = true;
    } else if (held_ms >= 30 && held_ms < SHORT_PRESS_MAX_MS) {   // >= 30 ms: ignore contact bounce
        short_press = true;
    }
}

/* Average the gyro while the sensor is still: that average is the bias to subtract. */
static void calibrate_gyro()
{
    printf("Calibrating the gyroscope: keep the sensor STILL for 2 s...\r\n");
    led = 1;
    float sum[3] = {0, 0, 0};
    int count = 0;
    for (int i = 0; i < GYRO_CAL_SAMPLES; i++) {
        MotionSample s;
        if (imu.read(s)) {
            for (int k = 0; k < 3; k++) {
                sum[k] += s.gyro_dps[k];
            }
            count++;
        }
        ThisThread::sleep_for(10ms);
    }
    led = 0;
    if (count == 0) {
        printf("Calibration failed: no readings from the sensor\r\n");
        return;
    }
    float bias[3] = {sum[0] / count, sum[1] / count, sum[2] / count};
    orientation.set_gyro_bias(bias);
    printf("Gyro bias (x10, deg/s): x=%d y=%d z=%d - done\r\n",
           (int)lroundf(bias[0] * 10), (int)lroundf(bias[1] * 10), (int)lroundf(bias[2] * 10));
}

/* Record the magnetometer's min/max per axis while the user turns the sensor around. */
static void calibrate_compass()
{
    printf("Compass calibration: turn the sensor slowly in ALL directions (every side up, like drawing a ball) for 15 s...\r\n");
    orientation.start_mag_calibration();
    float raw_min = 1e9f, raw_max = 0;            // field strength before calibration, for the report

    Timer t;
    t.start();
    int next_report_s = 3;
    while (t.elapsed_time() < COMPASS_CAL_TIME) {
        MotionSample s;
        if (imu.read(s)) {
            orientation.add_mag_calibration_sample(s);
            float m = sqrtf(s.mag_mgauss[0] * s.mag_mgauss[0] + s.mag_mgauss[1] * s.mag_mgauss[1]
                            + s.mag_mgauss[2] * s.mag_mgauss[2]);
            raw_min = m < raw_min ? m : raw_min;
            raw_max = m > raw_max ? m : raw_max;
        }
        int elapsed_ms = (int)duration_cast<milliseconds>(t.elapsed_time()).count();
        led = (elapsed_ms / 250) % 2;             // blink at 2 Hz
        if (elapsed_ms >= next_report_s * 1000) {
            printf("  %d s: range so far x=%d y=%d z=%d mG (each should reach 300+)\r\n", next_report_s,
                   (int)orientation.mag_cal_range(0), (int)orientation.mag_cal_range(1),
                   (int)orientation.mag_cal_range(2));
            next_report_s += 3;
        }
        ThisThread::sleep_for(20ms);
    }
    led = 0;

    const char *reason = "";
    if (!orientation.finish_mag_calibration(&reason)) {
        printf("Compass calibration REFUSED: %s. Hold B1 for 2 s to try again.\r\n", reason);
        return;
    }
    printf("Compass offsets (mG): x=%d y=%d z=%d, scales (x100): x=%d y=%d z=%d\r\n",
           (int)lroundf(orientation.mag_offset(0)), (int)lroundf(orientation.mag_offset(1)),
           (int)lroundf(orientation.mag_offset(2)), (int)lroundf(orientation.mag_scale(0) * 100),
           (int)lroundf(orientation.mag_scale(1) * 100), (int)lroundf(orientation.mag_scale(2) * 100));
    printf("Field strength was %d..%d mG while turning; calibrated strength %d mG\r\n",
           (int)raw_min, (int)raw_max, (int)lroundf(orientation.mag_strength()));
    printf("Compass calibrated: heading + yaw correction ON\r\n");
}

/* Mbed OS 6's printf has no %f, so numbers are written as fixed-point text by hand.
 * Appends " <label><value>" to the line, right-aligned in `width` characters. */
static void add(char *line, size_t size, const char *label, float value, int decimals, int width)
{
    char num[16];
    if (decimals == 1) {
        int tenths = (int)lroundf(value * 10.0f);
        int a = tenths < 0 ? -tenths : tenths;
        snprintf(num, sizeof(num), "%s%d.%d", tenths < 0 ? "-" : "", a / 10, a % 10);
    } else {
        snprintf(num, sizeof(num), "%d", (int)lroundf(value));
    }
    size_t len = strlen(line);
    int pad = width - (int)strlen(num);
    snprintf(line + len, size - len, "%s", label);
    len = strlen(line);
    while (pad-- > 0 && len + 1 < size) {
        line[len++] = ' ';
    }
    line[len] = '\0';
    snprintf(line + len, size - len, "%s", num);
}

/* The data line. The Python viewer parses exactly this format: keep it in sync with
 * viewer/data_source.py if you change it. */
static void print_line(const MotionSample &s)
{
    char line[220] = "";
    const float *g = orientation.gyro_dps();
    add(line, sizeof(line), "acc[mg] x=", s.acc_mg[0], 0, 6);
    add(line, sizeof(line), " y=", s.acc_mg[1], 0, 6);
    add(line, sizeof(line), " z=", s.acc_mg[2], 0, 6);
    add(line, sizeof(line), " | gyro[dps] x=", g[0], 1, 6);
    add(line, sizeof(line), " y=", g[1], 1, 6);
    add(line, sizeof(line), " z=", g[2], 1, 6);
    add(line, sizeof(line), " | mag[mG] x=", s.mag_mgauss[0], 0, 5);
    add(line, sizeof(line), " y=", s.mag_mgauss[1], 0, 5);
    add(line, sizeof(line), " z=", s.mag_mgauss[2], 0, 5);
    add(line, sizeof(line), " | pitch=", orientation.pitch(), 1, 6);
    add(line, sizeof(line), " roll=", orientation.roll(), 1, 6);
    add(line, sizeof(line), " yaw=", orientation.yaw(), 1, 6);
    add(line, sizeof(line), " heading=", orientation.heading(), 1, 6);
    printf("%s\r\n", line);
}

int main()
{
    printf("\r\n=== Motion controller prototype (LSM9DS0) ===\r\n");

    if (!imu.begin()) {
        printf("LSM9DS0 not found. Check: 3V -> 3V3, GND -> GND, SDA -> D14, SCL -> D15.\r\n");
        printf("If the wiring is right, add 4.7 kOhm pull-ups from SDA and from SCL to 3V3.\r\n");
        while (true) {                            // fast blink = "sensor missing"
            led = !led;
            ThisThread::sleep_for(100ms);
        }
    }
    printf("Sensor OK (+-4 g, +-2000 deg/s, +-4 gauss)\r\n");

    calibrate_gyro();

    MotionSample sample;
    while (!imu.read(sample)) {
        ThisThread::sleep_for(10ms);
    }
    orientation.start(sample);
    button.fall(on_button_down);
    button.rise(on_button_up);
    printf("Running: 25 lines/s. B1 short press = re-calibrate gyro + yaw 0, hold B1 2 s = compass calibration.\r\n");

    Timer timer;
    timer.start();
    int loops = 0;
    int read_errors = 0;
    // Fixed 10 ms ticks (sleep_until, not sleep_for): printing a line takes ~13 ms at 115200 baud,
    // and with sleep_for that time would add up (measured: 18 lines/s instead of 25).
    auto next_tick = Kernel::Clock::now();

    while (true) {
        next_tick += milliseconds(LOOP_MS);
        auto now = Kernel::Clock::now();
        if (now - next_tick > 50ms) {
            next_tick = now;                      // far behind (e.g. after a calibration): don't race to catch up
        }                                         // (a few ms late after printing is fine: the next tick catches up)
        ThisThread::sleep_until(next_tick);
        float dt = duration<float>(timer.elapsed_time()).count();   // real seconds since last loop
        timer.reset();

        // While B1 is held past 2 s, light LD2: "release now for the compass calibration"
        if (button.read() == 0 && press_timer.elapsed_time() >= milliseconds(LONG_PRESS_MS)) {
            led = 1;
        }

        if (short_press || long_press) {
            bool compass = long_press;
            short_press = false;
            long_press = false;
            led = 0;
            if (compass) {
                calibrate_compass();
            } else {
                calibrate_gyro();
                orientation.zero_yaw();
                printf("Yaw set to 0\r\n");
            }
            timer.reset();                        // don't count the calibration pause as movement
            next_tick = Kernel::Clock::now();
            continue;
        }

        if (!imu.read(sample)) {
            if (++read_errors % 100 == 1) {       // print once, then once a second
                printf("I2C read error (loose wire?)\r\n");
            }
            continue;
        }

        orientation.update(sample, dt);
        if (++loops % PRINT_EVERY == 0) {
            print_line(sample);
        }
    }
}
