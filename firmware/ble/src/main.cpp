/*
 * BLE test program: NUCLEO-F401RE + X-NUCLEO-IDB05A1 shield (BlueNRG-MS), Mbed OS 6.
 *
 * The board is the GAP Peripheral / GATT Server. It advertises as "IoT-Nucleo".
 * A phone (GAP Central / GATT Client, e.g. nRF Connect) connects and uses one
 * custom service with three characteristics:
 *
 *   LED          read, write    uint8         01 = green LED (LD2) on, 00 = off
 *   Button       read, notify   uint8         01 = blue button (B1) pressed, 00 = released
 *   Temperature  read, notify   int16, LE     chip temperature in hundredths of °C (2860 = 28.60 °C)
 *
 * Notifications only reach the phone after it subscribes, i.e. writes 0x0001
 * to the characteristic's CCCD (0x2902). The BLE stack adds the CCCD for us
 * because the characteristic has the NOTIFY property.
 *
 * Built from the lab example BLE_GattServer_CharacteristicUpdates (same API),
 * but self-contained in one file. Test steps: firmware/ble/README.md.
 */

#include "mbed.h"
#include "ble/BLE.h"

using namespace std::literals::chrono_literals;   // OK here: this project is Mbed OS 6

static const char DEVICE_NAME[] = "IoT-Nucleo";

/* ---- GATT table (the phone app must use exactly the same UUIDs) ---------- */
static const char SERVICE_UUID[] = "0000a000-74c5-4dc0-aeb0-3b8180d4be95";
static const char LED_UUID[]     = "0000a001-74c5-4dc0-aeb0-3b8180d4be95";
static const char BUTTON_UUID[]  = "0000a002-74c5-4dc0-aeb0-3b8180d4be95";
static const uint16_t TEMPERATURE_UUID = 0x2A6E;  // standard SIG "Temperature": sint16, 0.01 °C

/* ---- Board hardware (no wiring: all on the Nucleo itself) ---------------- */
// The shield uses D3, D7, D11, D12, A0 and A1, so LD2 on D13 is free.
static DigitalOut led(LED1);
static InterruptIn button(BUTTON1);               // B1 (USER_BUTTON in Mbed OS 5), reads 0 while pressed
static AnalogIn chip_temp(ADC_TEMP);              // temperature sensor inside the STM32

/* All BLE work and sensor updates run one at a time on this queue (main thread). */
static events::EventQueue event_queue(32 * EVENTS_EVENT_SIZE);

/* ---- Characteristic values and "User Description" descriptors (0x2901) --- */
// nRF Connect shows the description text as the characteristic's name.
static uint8_t led_value = 0;
static uint8_t button_value = 0;
static uint8_t temperature_value[2] = {0, 0};     // int16, little-endian

static char led_name[] = "LED";
static char button_name[] = "Button";
static char temperature_name[] = "Temperature";

static GattAttribute led_desc(UUID(BLE_UUID_DESCRIPTOR_CHAR_USER_DESC),
                              (uint8_t *)led_name, sizeof(led_name) - 1, sizeof(led_name) - 1, false);
static GattAttribute button_desc(UUID(BLE_UUID_DESCRIPTOR_CHAR_USER_DESC),
                                 (uint8_t *)button_name, sizeof(button_name) - 1, sizeof(button_name) - 1, false);
static GattAttribute temperature_desc(UUID(BLE_UUID_DESCRIPTOR_CHAR_USER_DESC),
                                      (uint8_t *)temperature_name, sizeof(temperature_name) - 1,
                                      sizeof(temperature_name) - 1, false);

static GattAttribute *led_descs[] = {&led_desc};
static GattAttribute *button_descs[] = {&button_desc};
static GattAttribute *temperature_descs[] = {&temperature_desc};

static GattCharacteristic led_char(
    UUID(LED_UUID), &led_value, sizeof(led_value), sizeof(led_value),
    GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_READ | GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_WRITE,
    led_descs, 1, false);

static GattCharacteristic button_char(
    UUID(BUTTON_UUID), &button_value, sizeof(button_value), sizeof(button_value),
    GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_READ | GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_NOTIFY,
    button_descs, 1, false);

static GattCharacteristic temperature_char(
    UUID(TEMPERATURE_UUID), temperature_value, sizeof(temperature_value), sizeof(temperature_value),
    GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_READ | GattCharacteristic::BLE_GATT_CHAR_PROPERTIES_NOTIFY,
    temperature_descs, 1, false);

static GattCharacteristic *iot_chars[] = {&led_char, &button_char, &temperature_char};
static GattService iot_service(UUID(SERVICE_UUID), iot_chars, sizeof(iot_chars) / sizeof(iot_chars[0]));

static bool ble_ready = false;

/* ---- Sensors -------------------------------------------------------------- */

static float chip_temperature_c()
{
    // STM32F401 datasheet: 0.76 V at 25 °C, +2.5 mV per °C (see docs/sensors.md)
    return (chip_temp.read() * 3.3f - 0.76f) / 0.0025f + 25.0f;
}

/* Every second: measure, store in the characteristic, notify subscribers. */
static void update_temperature()
{
    static int count = 0;
    float celsius = chip_temperature_c();
    int16_t hundredths = (int16_t)lroundf(celsius * 100.0f);
    temperature_value[0] = hundredths & 0xFF;          // little-endian: low byte first
    temperature_value[1] = (hundredths >> 8) & 0xFF;

    if (ble_ready) {
        // write() updates the value AND sends a notification if the phone subscribed
        BLE::Instance().gattServer().write(temperature_char.getValueHandle(), temperature_value, 2);
    }
    if (++count % 5 == 0) {
        // Mbed OS 6's default printf has no %f, so print the hundredths as "whole.fraction"
        int whole = hundredths / 100;
        int fraction = (hundredths < 0 ? -hundredths : hundredths) % 100;
        printf("Temperature: %d.%02d C (sent as %d)\r\n", whole, fraction, (int)hundredths);
    }
}

/* Runs on the event queue 20 ms after the button changes (simple debounce). */
static void check_button()
{
    uint8_t pressed = (button.read() == 0) ? 1 : 0;
    if (pressed == button_value) {
        return;                                        // bounce, nothing changed
    }
    button_value = pressed;
    printf("Button %s\r\n", pressed ? "pressed" : "released");
    if (ble_ready) {
        BLE::Instance().gattServer().write(button_char.getValueHandle(), &button_value, 1);
    }
}

/* Interrupt context: only schedule work, never call BLE or printf here. */
static void button_isr()
{
    event_queue.call_in(20ms, check_button);
}

/* Reject LED writes that aren't exactly one byte 00 or 01 (like the lab example). */
static void authorize_led_write(GattWriteAuthCallbackParams *params)
{
    if (params->offset != 0) {
        params->authorizationReply = AUTH_CALLBACK_REPLY_ATTERR_INVALID_OFFSET;
    } else if (params->len != 1) {
        params->authorizationReply = AUTH_CALLBACK_REPLY_ATTERR_INVALID_ATT_VAL_LENGTH;
    } else if (params->data[0] > 1) {
        params->authorizationReply = AUTH_CALLBACK_REPLY_ATTERR_WRITE_NOT_PERMITTED;
    } else {
        params->authorizationReply = AUTH_CALLBACK_REPLY_SUCCESS;
        return;
    }
    printf("LED write rejected (send exactly 00 or 01)\r\n");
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

class IotEvents : public ble::Gap::EventHandler, public ble::GattServer::EventHandler {
private:
    /* Gap::EventHandler */
    void onConnectionComplete(const ble::ConnectionCompleteEvent &event) override
    {
        if (event.getStatus() == BLE_ERROR_NONE) {
            printf("Connected (the phone is now the GATT client)\r\n");
        } else {
            printf("Connection failed, advertising again\r\n");
            start_advertising();
        }
    }

    void onDisconnectionComplete(const ble::DisconnectionCompleteEvent &event) override
    {
        printf("Disconnected\r\n");
        start_advertising();
    }

    /* GattServer::EventHandler */
    void onDataWritten(const GattWriteCallbackParams &params) override
    {
        if (params.handle == led_char.getValueHandle() && params.len == 1) {
            led = params.data[0];
            printf("LED %s (written by the phone)\r\n", params.data[0] ? "ON" : "OFF");
        }
    }

    void onUpdatesEnabled(const GattUpdatesEnabledCallbackParams &params) override
    {
        printf("Notifications ON for %s\r\n", name_of(params.attHandle));
    }

    void onUpdatesDisabled(const GattUpdatesDisabledCallbackParams &params) override
    {
        printf("Notifications OFF for %s\r\n", name_of(params.attHandle));
    }

    static const char *name_of(GattAttribute::Handle_t handle)
    {
        if (handle == button_char.getValueHandle()) {
            return "Button";
        }
        if (handle == temperature_char.getValueHandle()) {
            return "Temperature";
        }
        return "?";
    }
};

static IotEvents iot_events;

/* Called once the BLE stack (and the shield) are up. */
static void on_init_complete(BLE::InitializationCompleteCallbackContext *context)
{
    if (context->error) {
        printf("BLE init FAILED: %s - is the X-NUCLEO-IDB05A1 shield plugged in?\r\n",
               BLE::errorToString(context->error));
        return;
    }
    printf("BLE initialized\r\n");

    BLE &ble = context->ble;
    led_char.setWriteAuthorizationCallback(authorize_led_write);
    ble_error_t err = ble.gattServer().addService(iot_service);
    if (err) {
        printf("Adding the service failed: %s\r\n", BLE::errorToString(err));
        return;
    }
    ble.gattServer().setEventHandler(&iot_events);
    ble.gap().setEventHandler(&iot_events);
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
    printf("\r\n=== BLE test program (%s) ===\r\n", DEVICE_NAME);

    BLE &ble = BLE::Instance();
    ble.onEventsToProcess(schedule_ble_events);
    ble_error_t err = ble.init(on_init_complete);
    if (err) {
        printf("BLE::init error: %s\r\n", BLE::errorToString(err));
    }

    button.fall(button_isr);
    button.rise(button_isr);
    event_queue.call_every(1000ms, update_temperature);

    event_queue.dispatch_forever();
}
