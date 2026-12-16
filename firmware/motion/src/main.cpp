/*
 * Motion-controller prototype: NUCLEO-F401RE + Adafruit FLORA LSM9DS0, Mbed OS 6.
 *
 * Reads the accelerometer, gyroscope and magnetometer 100 times a second, computes
 * pitch / roll / yaw / compass heading, and prints everything 10 times a second
 * on the serial console (115200 baud):   ./flash.sh motion -m
 *
 * Blue button B1: re-measure the gyro bias (keep the sensor still) and set yaw back to 0.
 *
 * Files: lsm9ds0.*     the sensor driver (I2C registers)
 *        orientation.* the angle maths (complementary filter, compass heading)
 *        main.cpp      start-up, calibration, the loop and printing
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
static const int PRINT_EVERY = 10;                // print every 10th loop (10 Hz)
static const int CALIBRATION_SAMPLES = 200;       // 200 x 10 ms = 2 s

static DigitalOut led(LED1);                      // LD2: on while calibrating, fast blink = sensor not found
static InterruptIn button(BUTTON1);               // B1, the blue button
static volatile bool recalibrate_requested = false;

static Lsm9ds0 imu;                               // SDA = D14, SCL = D15
static Orientation orientation;

/* Interrupt context: only set a flag, the main loop does the work. */
static void on_button_pressed()
{
    recalibrate_requested = true;
}

/* Average the gyro while the sensor is still: that average is the bias to subtract. */
static void calibrate_gyro()
{
    printf("Calibrating the gyroscope: keep the sensor STILL for 2 s...\r\n");
    led = 1;
    float sum[3] = {0, 0, 0};
    int count = 0;
    for (int i = 0; i < CALIBRATION_SAMPLES; i++) {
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
    printf("Sensor OK (+-4 g, +-500 deg/s, +-4 gauss)\r\n");

    calibrate_gyro();

    MotionSample sample;
    while (!imu.read(sample)) {
        ThisThread::sleep_for(10ms);
    }
    orientation.start(sample);
    button.fall(on_button_pressed);
    printf("Running: 10 lines/s. Press the blue button (B1) to re-calibrate and set yaw to 0.\r\n");

    Timer timer;
    timer.start();
    int loops = 0;
    int read_errors = 0;

    while (true) {
        ThisThread::sleep_for(milliseconds(LOOP_MS));
        float dt = duration<float>(timer.elapsed_time()).count();   // real seconds since last loop
        timer.reset();

        if (recalibrate_requested) {
            recalibrate_requested = false;
            calibrate_gyro();
            orientation.zero_yaw();
            printf("Yaw set to 0\r\n");
            timer.reset();                        // don't count the 2 s pause as movement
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
