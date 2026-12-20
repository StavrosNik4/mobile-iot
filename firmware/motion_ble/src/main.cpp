/*
 * Motion controller over BLE ("IoT-Motion"): NUCLEO-F401RE + X-NUCLEO-IDB05A1 shield (BlueNRG-MS)
 * + Adafruit FLORA LSM9DS0 + RGB LED + buzzer, Mbed OS 6.
 *
 * The board is the GAP Peripheral / GATT Server. The phone app (GAP Central / GATT Client) uses
 * one custom service:
 *
 *   Orientation  read, notify   6 bytes   pitch, roll, yaw: 3 x int16 little-endian, hundredths
 *                                         of a degree (1234 = 12.34 deg), about 25 per second
 *   Command      write          1 byte    01 = yaw to 0
 *                                         02 = re-measure the gyro bias (keep still 2 s) + yaw to 0
 *                                         03 = compass calibration (turn in all directions 15 s)
 *   Feedback     write          1 byte    game event -> light + sound on the board (feedback.h):
 *                                         00 stop, 01 point, 02 life lost, 03 game over,
 *                                         04 countdown beep, 05 game start
 *
 * Notifications only reach the phone after it writes 0x0001 to the Orientation CCCD (0x2902);
 * the BLE stack adds the CCCD because the characteristic has the NOTIFY property.
 * The advertising packet carries the name; the scan response carries the 128-bit service UUID,
 * so the app can filter its scan by UUID.
 *
 * Everything runs on ONE event queue (main thread): BLE events, the 100 Hz sensor tick, and the
 * feedback patterns. Nothing blocks, so the calibrations are small state machines in the tick.
 *
 * Blue button B1 (same as motion/): short press = gyro bias + yaw 0, hold 2 s = compass calibration.
 * The human-readable data line of motion/ is still printed (10/s, 115200 baud), so the Python
 * viewer works with this firmware too, as a debugging tool.
 *
 * Files: lsm9ds0.* + orientation.*  copied from motion/ (sensor driver, angle maths)
 *        feedback.*                 RGB LED + buzzer patterns
 *        main.cpp                   GATT table, BLE events, sensor tick, calibrations
 * Wiring and nRF Connect test steps: firmware/motion_ble/README.md
 */

#include "mbed.h"
#include "ble/BLE.h"
#include "feedback.h"
#include "lsm9ds0.h"
#include "orientation.h"
#include <cmath>
#include <cstring>

using namespace std::chrono;
using namespace std::literals::chrono_literals;   // OK here: this project is Mbed OS 6

static const char DEVICE_NAME[] = "IoT-Motion";

/* ---- GATT table (the app must use exactly the same UUIDs and byte formats) ------------------ */
static const char SERVICE_UUID[]     = "0000c000-74c5-4dc0-aeb0-3b8180d4be95";
static const char ORIENTATION_UUID[] = "0000c001-74c5-4dc0-aeb0-3b8180d4be95";
static const char COMMAND_UUID[]     = "0000c002-74c5-4dc0-aeb0-3b8180d4be95";
static const char FEEDBACK_UUID[]    = "0000c003-74c5-4dc0-aeb0-3b8180d4be95";

static const uint8_t CMD_ZERO_YAW = 0x01;
static const uint8_t CMD_CALIBRATE_GYRO = 0x02;
static const uint8_t CMD_CALIBRATE_COMPASS = 0x03;

/* ---- Timing ---------------------------------------------------------------------------------- */
static const auto TICK = 10ms;                    // sensor + filter at 100 Hz
static const int NOTIFY_EVERY = 4;                // orientation notification every 4th tick: 25/s
static const int PRINT_EVERY = 10;                // serial data line every 10th tick: 10/s
static const int GYRO_CAL_TICKS = 200;            // 200 x 10 ms = 2 s
static const int COMPASS_CAL_MS = 15000;
static const int LONG_PRESS_MS = 2000;
static const int SHORT_PRESS_MAX_MS = 1000;

/* ---- Hardware ---------------------------------------------------------------------------------
 * The shield uses D3, D7, D11, D12, A0, A1. LSM9DS0: D14/D15 (I2C). RGB LED: D5/D6/D9.
 * Buzzer: D10. LD2 (D13) shows the calibrations. */
static events::EventQueue event_queue(32 * EVENTS_EVENT_SIZE);
static DigitalOut led(LED1);
static InterruptIn button(BUTTON1);               // B1, reads 0 while pressed
static Timer press_timer;
static volatile bool short_press = false;
static volatile bool long_press = false;

static Lsm9ds0 imu;
static Orientation orientation;
static Feedback feedback(event_queue);

/* ---- Characteristics, each with a User Description (0x2901) shown by nRF Connect ------------- */
static uint8_t orientation_value[6] = {0};
static uint8_t command_value = 0;
static uint8_t feedback_value = 0;

static char orientation_name[] = "Orientation (pitch, roll, yaw: int16 LE x0.01 deg)";
static char command_name[] = "Command (01 yaw 0, 02 gyro cal, 03 compass cal)";
static char feedback_name[] = "Feedback (00 stop, 01 point, 02 life lost, 03 game over, 04 tick, 05 start)";

static GattAttribute orientation_desc(UUID(BLE_UUID_DESCRIPTOR_CHAR_USER_DESC), (uint8_t *)orientation_name,
                                      sizeof(orientation_name) - 1, sizeof(orientation_name) - 1, false);
static GattAttribute command_desc(UUID(BLE_UUID_DESCRIPTOR_CHAR_USER_DESC), (uint8_t *)command_name,
                                  sizeof(command_name) - 1, sizeof(command_name) - 1, false);
static GattAttribute feedback_desc(UUID(BLE_UUID_DESCRIPTOR_CHAR_USER_DESC), (uint8_t *)feedback_name,
                                   sizeof(feedback_name) - 1, sizeof(feedback_name) - 1, false);
static GattAttribute *orientation_descs[] = {&orientation_desc};
static GattAttribute *command_descs[] = {&command_desc};
static GattAttribute *feedback_descs[] = {&feedback_desc};

static GattCharacteristic orientation_char(
    UUID(ORIENTATION_UUID), orientation_value, sizeof(orientation_value), sizeof(orientation_value),
    GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_READ | GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_NOTIFY,
    orientation_descs, 1, false);

static GattCharacteristic command_char(
    UUID(COMMAND_UUID), &command_value, 1, 1,
    GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_WRITE,
    command_descs, 1, false);

static GattCharacteristic feedback_char(
    UUID(FEEDBACK_UUID), &feedback_value, 1, 1,
    GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_WRITE,
    feedback_descs, 1, false);

static GattCharacteristic *motion_chars[] = {&orientation_char, &command_char, &feedback_char};
static GattService motion_service(UUID(SERVICE_UUID), motion_chars, sizeof(motion_chars) / sizeof(motion_chars[0]));

static bool ble_ready = false;
static bool connected = false;

/* ---- Sensor state ---------------------------------------------------------------------------- */
enum class Mode { RUNNING, GYRO_CAL, COMPASS_CAL };
static Mode mode = Mode::GYRO_CAL;                // start-up: measure the gyro bias first
static bool imu_ok = false;
static bool orientation_started = false;
static bool zero_yaw_after_cal = false;
static float gyro_sum[3];
static int gyro_count = 0;
static int cal_ticks = 0;
static Timer compass_timer;
static int next_report_s = 3;
static Timer dt_timer;
static int ticks = 0;
static int read_errors = 0;
static int notify_errors = 0;

/* ---- Calibrations (non-blocking: started here, finished in sensor_tick) ---------------------- */

static void start_gyro_calibration(bool zero_yaw)
{
    if (!imu_ok) {
        printf("No sensor: can't calibrate\r\n");
        return;
    }
    printf("Calibrating the gyroscope: keep the sensor STILL for 2 s...\r\n");
    gyro_sum[0] = gyro_sum[1] = gyro_sum[2] = 0;
    gyro_count = 0;
    cal_ticks = 0;
    zero_yaw_after_cal = zero_yaw;
    mode = Mode::GYRO_CAL;
    led = 1;
}

static void finish_gyro_calibration(const MotionSample &sample)
{
    led = 0;
    mode = Mode::RUNNING;
    if (gyro_count == 0) {
        printf("Calibration failed: no readings from the sensor\r\n");
        return;
    }
    float bias[3] = {gyro_sum[0] / gyro_count, gyro_sum[1] / gyro_count, gyro_sum[2] / gyro_count};
    orientation.set_gyro_bias(bias);
    printf("Gyro bias (x10, deg/s): x=%d y=%d z=%d - done\r\n",
           (int)lroundf(bias[0] * 10), (int)lroundf(bias[1] * 10), (int)lroundf(bias[2] * 10));
    if (!orientation_started) {
        orientation.start(sample);                // first angles from the accelerometer
        orientation_started = true;
        printf("Running: orientation over BLE 25/s, data lines 10/s.\r\n");
    }
    if (zero_yaw_after_cal) {
        orientation.zero_yaw();
        printf("Yaw set to 0\r\n");
    }
    dt_timer.reset();                             // don't count the calibration as movement
}

static void start_compass_calibration()
{
    if (!imu_ok || !orientation_started) {
        printf("Sensor not ready: can't calibrate the compass yet\r\n");
        return;
    }
    printf("Compass calibration: turn the sensor slowly in ALL directions (every side up) for 15 s...\r\n");
    orientation.start_mag_calibration();
    compass_timer.reset();
    compass_timer.start();
    next_report_s = 3;
    mode = Mode::COMPASS_CAL;
}

static void compass_calibration_step(const MotionSample &sample)
{
    orientation.add_mag_calibration_sample(sample);
    int elapsed_ms = (int)duration_cast<milliseconds>(compass_timer.elapsed_time()).count();
    led = (elapsed_ms / 250) % 2;                 // blink at 2 Hz
    if (elapsed_ms >= next_report_s * 1000) {
        printf("  %d s: range so far x=%d y=%d z=%d mG (each should reach 300+)\r\n", next_report_s,
               (int)orientation.mag_cal_range(0), (int)orientation.mag_cal_range(1),
               (int)orientation.mag_cal_range(2));
        next_report_s += 3;
    }
    if (elapsed_ms < COMPASS_CAL_MS) {
        return;
    }
    compass_timer.stop();
    led = 0;
    mode = Mode::RUNNING;
    const char *reason = "";
    if (!orientation.finish_mag_calibration(&reason)) {
        printf("Compass calibration REFUSED: %s. Try again (hold B1 2 s or command 03).\r\n", reason);
        return;
    }
    printf("Compass offsets (mG): x=%d y=%d z=%d, scales (x100): x=%d y=%d z=%d, strength %d mG\r\n",
           (int)lroundf(orientation.mag_offset(0)), (int)lroundf(orientation.mag_offset(1)),
           (int)lroundf(orientation.mag_offset(2)), (int)lroundf(orientation.mag_scale(0) * 100),
           (int)lroundf(orientation.mag_scale(1) * 100), (int)lroundf(orientation.mag_scale(2) * 100),
           (int)lroundf(orientation.mag_strength()));
    printf("Compass calibrated: heading + yaw correction ON\r\n");
}

/* ---- Output: BLE notification and serial line ------------------------------------------------ */

static int16_t hundredths(float degrees)
{
    long v = lroundf(degrees * 100.0f);
    return (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
}

/* Pack pitch, roll, yaw as 3 x int16 little-endian (low byte first) and notify. */
static void send_orientation()
{
    int16_t values[3] = {hundredths(orientation.pitch()), hundredths(orientation.roll()),
                         hundredths(orientation.yaw())};
    for (int i = 0; i < 3; i++) {
        orientation_value[2 * i] = values[i] & 0xFF;
        orientation_value[2 * i + 1] = (values[i] >> 8) & 0xFF;
    }
    if (!ble_ready || !connected) {
        return;
    }
    // write() stores the value (for reads) AND notifies the phone if it subscribed (CCCD = 0001).
    ble_error_t err = BLE::Instance().gattServer().write(orientation_char.getValueHandle(),
                                                         orientation_value, sizeof(orientation_value));
    if (err && ++notify_errors % 25 == 1) {       // e.g. the radio's buffers are full: skip this one
        printf("Notify failed (%s), %d so far\r\n", BLE::errorToString(err), notify_errors);
    }
}

/* Mbed OS 6's printf has no %f, so numbers are written as fixed-point text by hand.
 * Appends " <label><value>" to the line, right-aligned in `width` characters. (From motion/.) */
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

/* The same data line as motion/ (the Python viewer parses exactly this format). */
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

/* ---- The 100 Hz sensor tick (event queue) ---------------------------------------------------- */

static void sensor_tick()
{
    ticks++;
    float dt = duration<float>(dt_timer.elapsed_time()).count();   // real seconds since last tick
    dt_timer.reset();

    // B1 (flags set by the interrupts below). While B1 is held past 2 s, LD2 says "release now".
    if (short_press || long_press) {
        bool compass = long_press;
        short_press = false;
        long_press = false;
        led = 0;
        if (compass) {
            start_compass_calibration();
        } else {
            start_gyro_calibration(true);
        }
    } else if (button.read() == 0 && press_timer.elapsed_time() >= milliseconds(LONG_PRESS_MS)) {
        led = 1;
    }

    if (!imu_ok) {
        if (ticks % 10 == 0) {
            led = !led;                           // fast blink = "sensor missing" (BLE still works)
        }
        return;
    }

    MotionSample sample;
    if (!imu.read(sample)) {
        if (++read_errors % 100 == 1) {           // print once, then once a second
            printf("I2C read error (loose wire?)\r\n");
        }
        return;
    }

    if (mode == Mode::GYRO_CAL) {
        for (int k = 0; k < 3; k++) {
            gyro_sum[k] += sample.gyro_dps[k];
        }
        gyro_count++;
        if (++cal_ticks >= GYRO_CAL_TICKS) {
            finish_gyro_calibration(sample);
        }
        return;                                   // no angles while calibrating: keep still
    }

    // RUNNING or COMPASS_CAL: the angles keep updating (and are sent) during the compass calibration
    orientation.update(sample, dt);
    if (mode == Mode::COMPASS_CAL) {
        compass_calibration_step(sample);
    }
    if (ticks % NOTIFY_EVERY == 0) {
        send_orientation();
    }
    if (ticks % PRINT_EVERY == 0) {
        print_line(sample);
    }
}

/* Interrupt context: only measure and set flags. */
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

/* ---- Writes from the phone ------------------------------------------------------------------- */

static void handle_command(uint8_t cmd)
{
    printf("Command %02X from the phone\r\n", cmd);
    if (cmd == CMD_ZERO_YAW) {
        if (orientation_started) {
            orientation.zero_yaw();
            printf("Yaw set to 0\r\n");
        }
    } else if (cmd == CMD_CALIBRATE_GYRO) {
        start_gyro_calibration(true);
    } else if (cmd == CMD_CALIBRATE_COMPASS) {
        start_compass_calibration();
    }
}

/* Reject malformed writes, so nRF Connect shows an error instead of silently ignoring them. */
static void authorize_command_write(GattWriteAuthCallbackParams *params)
{
    if (params->offset != 0 || params->len != 1) {
        params->authorizationReply = AUTH_CALLBACK_REPLY_ATTERR_INVALID_ATT_VAL_LENGTH;
    } else if (params->data[0] < CMD_ZERO_YAW || params->data[0] > CMD_CALIBRATE_COMPASS) {
        params->authorizationReply = AUTH_CALLBACK_REPLY_ATTERR_WRITE_NOT_PERMITTED;
    } else {
        params->authorizationReply = AUTH_CALLBACK_REPLY_SUCCESS;
        return;
    }
    printf("Command write rejected: send exactly one byte 01, 02 or 03\r\n");
}

static void authorize_feedback_write(GattWriteAuthCallbackParams *params)
{
    if (params->offset != 0 || params->len != 1) {
        params->authorizationReply = AUTH_CALLBACK_REPLY_ATTERR_INVALID_ATT_VAL_LENGTH;
    } else if (params->data[0] > Feedback::LAST_EVENT) {
        params->authorizationReply = AUTH_CALLBACK_REPLY_ATTERR_WRITE_NOT_PERMITTED;
    } else {
        params->authorizationReply = AUTH_CALLBACK_REPLY_SUCCESS;
        return;
    }
    printf("Feedback write rejected: send exactly one byte 00..05\r\n");
}

/* ---- BLE: advertising, connections, GATT events ---------------------------------------------- */

static void start_advertising()
{
    ble::Gap &gap = BLE::Instance().gap();

    // Advertising packet (max 31 bytes): flags + name
    static uint8_t adv_buffer[ble::LEGACY_ADVERTISING_MAX_SIZE];
    ble::AdvertisingDataBuilder adv_data(adv_buffer);
    adv_data.setFlags();
    adv_data.setName(DEVICE_NAME);

    // Scan response (another 31 bytes, sent when a scanner asks): the 128-bit service UUID.
    // It doesn't fit next to the name in the advertising packet (2 + 18 + 12 > 31 bytes).
    static const UUID service_uuid(SERVICE_UUID);
    static uint8_t scan_buffer[ble::LEGACY_ADVERTISING_MAX_SIZE];
    ble::AdvertisingDataBuilder scan_data(scan_buffer);
    scan_data.setLocalServiceList(mbed::Span<const UUID>(&service_uuid, 1));

    ble::AdvertisingParameters adv_params(
        ble::advertising_type_t::CONNECTABLE_UNDIRECTED,
        ble::adv_interval_t(ble::millisecond_t(100)));

    ble_error_t err = gap.setAdvertisingParameters(ble::LEGACY_ADVERTISING_HANDLE, adv_params);
    if (!err) {
        err = gap.setAdvertisingPayload(ble::LEGACY_ADVERTISING_HANDLE, adv_data.getAdvertisingData());
    }
    if (!err) {
        err = gap.setAdvertisingScanResponse(ble::LEGACY_ADVERTISING_HANDLE, scan_data.getAdvertisingData());
    }
    if (!err) {
        err = gap.startAdvertising(ble::LEGACY_ADVERTISING_HANDLE, ble::adv_duration_t::forever());
    }
    if (err) {
        printf("Advertising failed: %s\r\n", BLE::errorToString(err));
        return;
    }
    printf("Advertising as \"%s\" - scan for it in nRF Connect or the app\r\n", DEVICE_NAME);
}

class MotionEvents : public ble::Gap::EventHandler, public ble::GattServer::EventHandler {
private:
    void onConnectionComplete(const ble::ConnectionCompleteEvent &event) override
    {
        if (event.getStatus() != BLE_ERROR_NONE) {
            printf("Connection failed, advertising again\r\n");
            start_advertising();
            return;
        }
        connected = true;
        printf("Connected (the phone is now the GATT client)\r\n");
        feedback.set_idle_color(0, 0, 40);        // dim blue = "connected"
        // 25 notifications/s need a short connection interval: ask for 15-30 ms (units of
        // 1.25 ms), no slave latency, 4 s supervision timeout (units of 10 ms). The phone decides.
        ble_error_t err = BLE::Instance().gap().updateConnectionParameters(
            event.getConnectionHandle(), ble::conn_interval_t(12), ble::conn_interval_t(24),
            ble::slave_latency_t(0), ble::supervision_timeout_t(400));
        if (err) {
            printf("Connection parameter request failed: %s\r\n", BLE::errorToString(err));
        }
    }

    void onConnectionParametersUpdateComplete(const ble::ConnectionParametersUpdateCompleteEvent &event) override
    {
        if (event.getStatus() == BLE_ERROR_NONE) {
            printf("Connection interval now %d x 1.25 ms\r\n", (int)event.getConnectionInterval().value());
        }
    }

    void onDisconnectionComplete(const ble::DisconnectionCompleteEvent &event) override
    {
        connected = false;
        printf("Disconnected\r\n");
        feedback.set_idle_color(0, 0, 0);
        feedback.play(Feedback::STOP);
        start_advertising();
    }

    void onDataWritten(const GattWriteCallbackParams &params) override
    {
        if (params.len != 1) {
            return;
        }
        if (params.handle == command_char.getValueHandle()) {
            handle_command(params.data[0]);
        } else if (params.handle == feedback_char.getValueHandle()) {
            printf("Feedback %s\r\n", Feedback::name(params.data[0]));
            feedback.play(params.data[0]);
        }
    }

    void onUpdatesEnabled(const GattUpdatesEnabledCallbackParams &params) override
    {
        printf("Orientation notifications ON\r\n");
    }

    void onUpdatesDisabled(const GattUpdatesDisabledCallbackParams &params) override
    {
        printf("Orientation notifications OFF\r\n");
    }
};

static MotionEvents motion_events;

static void on_init_complete(BLE::InitializationCompleteCallbackContext *context)
{
    if (context->error) {
        printf("BLE init FAILED: %s - is the X-NUCLEO-IDB05A1 shield plugged in?\r\n",
               BLE::errorToString(context->error));
        return;
    }
    printf("BLE initialized\r\n");

    BLE &ble = context->ble;
    command_char.setWriteAuthorizationCallback(authorize_command_write);
    feedback_char.setWriteAuthorizationCallback(authorize_feedback_write);
    ble_error_t err = ble.gattServer().addService(motion_service);
    if (err) {
        printf("Adding the service failed: %s\r\n", BLE::errorToString(err));
        return;
    }
    ble.gattServer().setEventHandler(&motion_events);
    ble.gap().setEventHandler(&motion_events);
    ble_ready = true;
    start_advertising();
}

/* The BLE stack asks us to process its events: do it on our event queue. */
static void schedule_ble_events(BLE::OnEventsToProcessCallbackContext *context)
{
    event_queue.call(callback(&context->ble, &BLE::processEvents));
}

int main()
{
    printf("\r\n=== Motion controller over BLE (%s) ===\r\n", DEVICE_NAME);

    feedback.begin();                             // LED red/green/blue + beep once the queue runs

    imu_ok = imu.begin();
    if (imu_ok) {
        printf("Sensor OK (+-4 g, +-2000 deg/s, +-4 gauss)\r\n");
        start_gyro_calibration(false);
    } else {
        printf("LSM9DS0 not found (3V -> 3V3, GND -> GND, SDA -> D14, SCL -> D15).\r\n");
        printf("BLE and the feedback still work, but no orientation is sent.\r\n");
    }

    button.fall(on_button_down);
    button.rise(on_button_up);

    BLE &ble = BLE::Instance();
    ble.onEventsToProcess(schedule_ble_events);
    ble_error_t err = ble.init(on_init_complete);
    if (err) {
        printf("BLE::init error: %s\r\n", BLE::errorToString(err));
    }

    dt_timer.start();
    event_queue.call_every(TICK, sensor_tick);
    event_queue.dispatch_forever();
}
