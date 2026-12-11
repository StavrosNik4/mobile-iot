/*
 * BLE RGB program: NUCLEO-F401RE + X-NUCLEO-IDB05A1 shield (BlueNRG-MS), Mbed OS 6.
 *
 * The board (GAP Peripheral / GATT Server) advertises as "IoT-RGB".
 * The phone (GAP Central / GATT Client, e.g. nRF Connect) writes a colour
 * to one characteristic, and an external RGB LED module shows it.
 *
 *   Color   read, write   3 bytes: R, G, B (each 00..FF)
 *           e.g. FF0000 = red, 00FF00 = green, 0000FF = blue,
 *                FFFFFF = white, 800080 = purple, 000000 = off
 *           Default after start-up: purple (800080), until the phone writes.
 *
 * Wiring (Elegoo RGB LED module, common cathode "-"):
 *   R -> D9    G -> D6    B -> D5    - -> GND
 * The BLE shield uses D3, D7, D11, D12, A0, A1, so these pins are free.
 *
 * Steps: firmware/ble_rgb/README.md
 */

#include "mbed.h"
#include "ble/BLE.h"

static const char DEVICE_NAME[] = "IoT-RGB";

/* ---- GATT table ----------------------------------------------------------- */
static const char SERVICE_UUID[] = "0000b000-74c5-4dc0-aeb0-3b8180d4be95";
static const char COLOR_UUID[]   = "0000b001-74c5-4dc0-aeb0-3b8180d4be95";

/* ---- RGB LED on three PWM pins -------------------------------------------- */
// Set to true if your module is common ANODE (its common pin goes to + instead of -):
// then the colours come out inverted (FF0000 lights cyan) until you flip this.
static const bool COMMON_ANODE = false;

// Pins match the wiring used in the lab (2026-12-11): the module's R pin is on D9
// and its B pin on D5. If the colours come out swapped, swap the pins here.
static PwmOut red(D9);      // TIM3
static PwmOut green(D6);    // TIM2
static PwmOut blue(D5);     // TIM3

static events::EventQueue event_queue(16 * EVENTS_EVENT_SIZE);

/* ---- Characteristic: 3 bytes R, G, B ---------------------------------------- */
// Default colour after start-up, before the phone writes one: purple (800080).
static const uint8_t DEFAULT_COLOR[3] = {0x80, 0x00, 0x80};

static uint8_t color_value[3] = {DEFAULT_COLOR[0], DEFAULT_COLOR[1], DEFAULT_COLOR[2]};
static char color_name[] = "Color (RRGGBB)";
static GattAttribute color_desc(UUID(BLE_UUID_DESCRIPTOR_CHAR_USER_DESC),
                                (uint8_t *)color_name, sizeof(color_name) - 1, sizeof(color_name) - 1, false);
static GattAttribute *color_descs[] = {&color_desc};

static GattCharacteristic color_char(
    UUID(COLOR_UUID), color_value, sizeof(color_value), sizeof(color_value),
    GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_READ | GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_WRITE,
    color_descs, 1, false);

static GattCharacteristic *rgb_chars[] = {&color_char};
static GattService rgb_service(UUID(SERVICE_UUID), rgb_chars, 1);

/* Show a colour: 0..255 per channel -> PWM duty cycle 0.0..1.0 */
static void set_color(uint8_t r, uint8_t g, uint8_t b)
{
    float fr = r / 255.0f, fg = g / 255.0f, fb = b / 255.0f;
    if (COMMON_ANODE) {
        fr = 1.0f - fr; fg = 1.0f - fg; fb = 1.0f - fb;
    }
    red = fr;
    green = fg;
    blue = fb;
    printf("Color R=%d G=%d B=%d  (hex %02X%02X%02X)\r\n", r, g, b, r, g, b);
}

/* Only accept exactly 3 bytes, so a wrong write gives a clear error in nRF Connect. */
static void authorize_color_write(GattWriteAuthCallbackParams *params)
{
    if (params->offset == 0 && params->len == 3) {
        params->authorizationReply = AUTH_CALLBACK_REPLY_SUCCESS;
        return;
    }
    params->authorizationReply = AUTH_CALLBACK_REPLY_ATTERR_INVALID_ATT_VAL_LENGTH;
    printf("Color write rejected: send exactly 3 bytes (RRGGBB), got %d\r\n", params->len);
}

/* ---- BLE: advertising, connections, GATT events --------------------------- */

static void start_advertising()
{
    ble::Gap &gap = BLE::Instance().gap();
    static uint8_t adv_buffer[ble::LEGACY_ADVERTISING_MAX_SIZE];
    ble::AdvertisingDataBuilder adv_data(adv_buffer);
    adv_data.setFlags();
    adv_data.setName(DEVICE_NAME);

    ble::AdvertisingParameters adv_params(
        ble::advertising_type_t::CONNECTABLE_UNDIRECTED,
        ble::adv_interval_t(ble::millisecond_t(100)));

    ble_error_t err = gap.setAdvertisingParameters(ble::LEGACY_ADVERTISING_HANDLE, adv_params);
    if (!err) {
        err = gap.setAdvertisingPayload(ble::LEGACY_ADVERTISING_HANDLE, adv_data.getAdvertisingData());
    }
    if (!err) {
        err = gap.startAdvertising(ble::LEGACY_ADVERTISING_HANDLE, ble::adv_duration_t::forever());
    }
    if (err) {
        printf("Advertising failed: %s\r\n", BLE::errorToString(err));
        return;
    }
    printf("Advertising as \"%s\" - scan for it in nRF Connect\r\n", DEVICE_NAME);
}

class RgbEvents : public ble::Gap::EventHandler, public ble::GattServer::EventHandler {
private:
    void onConnectionComplete(const ble::ConnectionCompleteEvent &event) override
    {
        if (event.getStatus() == BLE_ERROR_NONE) {
            printf("Connected\r\n");
        } else {
            start_advertising();
        }
    }

    void onDisconnectionComplete(const ble::DisconnectionCompleteEvent &event) override
    {
        printf("Disconnected\r\n");
        start_advertising();
    }

    void onDataWritten(const GattWriteCallbackParams &params) override
    {
        if (params.handle == color_char.getValueHandle() && params.len == 3) {
            set_color(params.data[0], params.data[1], params.data[2]);
        }
    }
};

static RgbEvents rgb_events;

static void on_init_complete(BLE::InitializationCompleteCallbackContext *context)
{
    if (context->error) {
        printf("BLE init FAILED: %s - is the X-NUCLEO-IDB05A1 shield plugged in?\r\n",
               BLE::errorToString(context->error));
        return;
    }
    printf("BLE initialized\r\n");

    BLE &ble = context->ble;
    color_char.setWriteAuthorizationCallback(authorize_color_write);
    ble_error_t err = ble.gattServer().addService(rgb_service);
    if (err) {
        printf("Adding the service failed: %s\r\n", BLE::errorToString(err));
        return;
    }
    ble.gattServer().setEventHandler(&rgb_events);
    ble.gap().setEventHandler(&rgb_events);
    start_advertising();
}

static void schedule_ble_events(BLE::OnEventsToProcessCallbackContext *context)
{
    event_queue.call(callback(&context->ble, &BLE::processEvents));
}

int main()
{
    printf("\r\n=== BLE RGB program (%s) ===\r\n", DEVICE_NAME);

    // 1 kHz PWM: fast enough that the LED doesn't flicker
    red.period_ms(1);
    green.period_ms(1);
    blue.period_ms(1);

    // Short self-test so you can check the wiring before connecting the phone
    set_color(255, 0, 0); thread_sleep_for(400);
    set_color(0, 255, 0); thread_sleep_for(400);
    set_color(0, 0, 255); thread_sleep_for(400);
    set_color(DEFAULT_COLOR[0], DEFAULT_COLOR[1], DEFAULT_COLOR[2]);   // stays until the phone writes

    BLE &ble = BLE::Instance();
    ble.onEventsToProcess(schedule_ble_events);
    ble_error_t err = ble.init(on_init_complete);
    if (err) {
        printf("BLE::init error: %s\r\n", BLE::errorToString(err));
    }

    event_queue.dispatch_forever();
}
