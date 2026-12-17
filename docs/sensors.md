# Lab sensors on the NUCLEO-F401RE (Mbed OS 5)

This file collects the useful parts from the Elegoo kits in the lab and translates them from **Arduino UNO** to our **NUCLEO-F401RE + Mbed OS 5.15**. The kit PDFs in `guides/` (`37 SENSOR KIT TUTORIAL…`, `Elegoo Super Starter Kit…`) have the pictures and wiring diagrams. That folder is git-ignored, so ask a team member for them. This file tells you what changes on our board.

The pin names, PWM timers and code below were checked against the Mbed OS 5.15.6 sources we build with. The code snippets compile in this project (see "Verified" at the end).

---

## 1. Arduino → Nucleo: the 10 things that change

1. **Pin names**: the Nucleo has the same Arduino header, so `D2`…`D15` and `A0`…`A5` are where you expect, and Mbed accepts those names directly: `DigitalIn s(D2);`. (Arduino code says `2` or `A0`. Write `D2` / `A0`.)
2. **3.3 V logic, not 5 V.** Outputs go to 3.3 V. Most digital pins *tolerate* 5 V coming in, but **not when used as analog inputs**. The ADC measures **0–3.3 V** only. Rules:
   - Power **analog** sensors from **3V3**, so their output can never exceed 3.3 V.
   - 5 V-only modules (HC-SR04, relay, servo, LCD, DS1307) go on **5V**. Read their outputs on a **digital** pin (D2–D12), never on A0–A5.
3. **`analogRead()` is a float.** `AnalogIn a(A0); a.read()` gives **0.0 – 1.0** (= Arduino's `analogRead()/1023`). Volts = `a.read() * 3.3f`. `a.read_u16()` gives 0–65535 (not 0–1023). Every Arduino formula with `1023` becomes `1.0`.
4. **I2C is on D14 (SDA) / D15 (SCL)**, the two pins next to AREF, **not A4/A5** like on the UNO. In Mbed: `I2C i2c(I2C_SDA, I2C_SCL);`.
5. **Mbed I2C wants the 8-bit address**: the datasheet's 7-bit address shifted left. MPU-6050 `0x68` → `0x68 << 1` (= `0xD0`).
6. **D0 / D1 are taken.** They are the USB serial port to the PC (where `printf` goes). Don't wire sensors there.
7. **D13 is also LED1 (the green LD2).** Anything on D13 makes the LED flicker. It's also SPI SCK, which a BLE shield may need.
8. **`analogWrite()` → `PwmOut`.** `PwmOut p(D9); p.period_ms(20); p.write(0.5f);` (duty **0.0–1.0**, not 0–255). Pins on the **same timer share one period** (see the table in section 2).
9. **`delay(ms)` → `thread_sleep_for(ms)`**, `delayMicroseconds(us)` → `wait_us(us)`, `millis()` → a `Timer` (`t.read_ms()`). These are OS 5 APIs. Don't use OS 6 `500ms` literals.
10. **Interrupts** (`attachInterrupt`) → `InterruptIn`. The callback runs in **interrupt context**: no `printf`, no `thread_sleep_for`, nothing slow. Set a flag, or hand the work to an `EventQueue` (example in section 4).

**The pins in the examples are only suggestions.** Some examples use the same pin, so pick free pins from the table in section 2 when you combine them.

**Arduino libraries don't work** (`DHT.h`, `NewPing.h`, `Wire.h`, `Servo.h`, `LiquidCrystal.h`…). For each sensor below, either Mbed's built-in classes are enough, or there's a small driver you can paste.

**Elegoo module pin labels**: `-` = GND, middle pin (or `+`) = VCC, `S` = signal. The 4-pin red modules are labelled `AO` (analog out), `G` (GND), `+` (VCC), `DO` (digital out).

---

## 2. Nucleo pin cheat sheet

| Header | MCU pin | Digital | Analog in | PWM (timer) | Notes |
|---|---|---|---|---|---|
| D0 / D1 | PA_3 / PA_2 | — | — | — | **USB serial to PC: don't use** |
| D2 | PA_10 | ✓ | | TIM1 | |
| D3 | PB_3 | ✓ | | TIM2 (CH2) | **Same PWM channel as A1** |
| D4 | PB_5 | ✓ | | TIM3 (CH2) | Same PWM channel as D9 |
| D5 | PB_4 | ✓ | | TIM3 (CH1) | Same PWM channel as D12 |
| D6 | PB_10 | ✓ | | TIM2 | |
| D7 | PA_8 | ✓ | | TIM1 | |
| D8 | PA_9 | ✓ | | TIM1 | |
| D9 | PC_7 | ✓ | | TIM3 (CH2) | |
| D10 | PB_6 | ✓ | | TIM4 | SPI CS (default) |
| D11 | PA_7 | ✓ | | TIM1 | SPI MOSI |
| D12 | PA_6 | ✓ | | TIM3 (CH1) | SPI MISO |
| D13 | PA_5 | ✓ | | TIM2 (CH1) | **= LED1 (green LD2)**, SPI SCK |
| D14 / D15 | PB_9 / PB_8 | ✓ | | TIM4 | **I2C SDA / SCL** |
| A0, A1, A2 | PA_0, PA_1, PA_4 | ✓ | ✓ | A0, A1: TIM2 | A0 shares a PWM channel with D13, A1 with D3 |
| A3, A4, A5 | PB_0, PC_1, PC_0 | ✓ | ✓ | A3: TIM1 | A4/A5 are **not** I2C on the Nucleo |
| `USER_BUTTON` | PC_13 | ✓ | | | Blue B1 button, pressed = 0 |
| `ADC_TEMP` | internal | | ✓ | | Chip temperature sensor (no wiring) |

**With the BLE shield (X-NUCLEO-IDB05A1) plugged in, these pins are taken: D3 (SPI SCK), D7, D11, D12, A0, A1.** D13/LD2 stays free. The ultrasonic program's Echo is on D3, so move it (for example to D4) when combining it with BLE.

PWM timers: **TIM1** = D2 D7 D8 D11 A3 · **TIM2** = D3 D6 D13 A0 A1 · **TIM3** = D4 D5 D9 D12 · **TIM4** = D10 D14 D15. Two `PwmOut`s that need different frequencies (a servo at 50 Hz and a buzzer at 1 kHz) must be on **different timers**.

**Power**: the header's **3V3** and **5V** pins work when the board is on USB, but together they supply only a few hundred mA. Motors, servos, steppers and long relay use need the kit's **breadboard power supply module** (9 V adapter → 5 V/3.3 V rails). **Always connect its GND to the Nucleo GND.**

---

## 3. Best sensors for the project (BLE-friendly, easy on Mbed)

| Sensor | Measures | Interface | Power on Nucleo | Effort |
|---|---|---|---|---|
| **Chip temperature** (`ADC_TEMP`) | MCU temperature | internal ADC | none | trivial, no wiring |
| **DHT11** | temperature + humidity | 1 data wire, custom timing | 5V (data on D2–D12) | small driver (below) |
| **NTC thermistor module** | temperature | analog | 3V3 | trivial + formula |
| **Photoresistor (LDR)** | light level | analog | 3V3 | trivial |
| **HC-SR04 ultrasonic** ✓ | distance 2–400 cm | trigger + echo pulse | **5V** (echo on D2–D12) | small, tested on board |
| **HC-SR501 PIR** | motion (people) | digital | 5V (output is 3.3 V) | trivial |
| **GY-521 (MPU-6050)** | acceleration, rotation, temperature | I2C | 3V3 or 5V | small (register reads) |
| **Sound sensor** | loudness / clap | analog + digital | 3V3 | trivial |
| **Water level** | water depth / leak | analog | **3V3** | trivial |
| **Joystick** | 2 axes + button | 2 analog + digital | 3V3 | trivial |
| **DS18B20** | temperature, waterproof-style probe | 1-Wire | 3V3 | needs a 1-Wire driver (more work) |

Good **actuators** for "the phone controls the board": RGB LED (PWM), active/passive buzzer, relay, SG90 servo, the on-board LED, and the LCD 1602 for local display.

---

## 4. Code patterns (Mbed OS 5)

```cpp
#include "mbed.h"

// Digital sensor module (button, tilt, PIR, reed, flame DO, ...)
DigitalIn tilt(D2, PullUp);          // PullUp only for bare switches; modules with
                                     // their own resistor/comparator: DigitalIn s(D2);
// if (tilt.read() == 0) { ... }

// Analog sensor module (LDR, NTC, joystick, sound AO, water level)
AnalogIn ldr(A0);
// float level = ldr.read();         // 0.0 .. 1.0
// float volts = level * 3.3f;

// React to a pin change without polling: InterruptIn + EventQueue.
// The callback then runs in a normal thread, so printf etc. are allowed.
EventQueue queue(16 * EVENTS_EVENT_SIZE);
Thread event_thread;
InterruptIn pir(D3);
void motion_started() { printf("motion!\r\n"); }

// int main() {
//     event_thread.start(callback(&queue, &EventQueue::dispatch_forever));
//     pir.rise(queue.event(motion_started));
//     ...
// }
```

`printf` goes to the PC over USB (D0/D1). Read it with `pio device monitor` (9600 baud) or `./flash.sh -m`.

---

## 5. Sensor by sensor

### Chip temperature: `ADC_TEMP` (no hardware) ✓ tested on board
- **✓ On the board (2026-12-11):** it reads a plausible 21.1–21.8 °C at room temperature (logged by `firmware/ble`, Mbed OS 6).
The STM32 has a temperature sensor inside. It measures the **chip**, which runs a few °C above room temperature, and each chip has an offset of about ±1.5 °C. It's fine for a demo, and it needs **no wiring**.
```cpp
AnalogIn chip_temp(ADC_TEMP);
float chip_temperature_c() {
    // STM32F401 datasheet: 0.76 V at 25 °C, +2.5 mV per °C
    return (chip_temp.read() * 3.3f - 0.76f) / 0.0025f + 25.0f;
}
```

### DHT11: temperature + humidity (37 kit L4, Starter kit L11)
- Range 0–50 °C ±2 °C, 20–90 % RH ±5 %, whole numbers only. **Read at most once every 2 s.**
- Pins: `-` GND, middle VCC → **5V**, `S` data → **D2–D12** (5 V-tolerant). The module has its own 10 kΩ pull-up.
- The protocol uses its own timing: the board pulls the line low for 18 ms, then the sensor sends 40 bits, where a long high pulse is a 1 and a short one is a 0. Arduino's `DHT.h` does this. On Mbed, use this driver:
```cpp
static Timer dht_timer;

static bool dht_wait(DigitalInOut &pin, int level, int timeout_us) {
    int start = dht_timer.read_us();
    while (pin.read() != level) {
        if (dht_timer.read_us() - start > timeout_us) return false;
    }
    return true;
}

// Returns false on a timeout or a checksum error (just try again in 2 s).
bool dht11_read(PinName pin, int &temp_c, int &humidity) {
    DigitalInOut data(pin);
    uint8_t b[5] = {0, 0, 0, 0, 0};

    data.output();
    data = 0;                       // start signal: >= 18 ms low
    thread_sleep_for(20);
    dht_timer.reset();
    dht_timer.start();
    {
        CriticalSectionLock lock;   // ~4 ms without interrupts so the timing is exact
        data.input();               // release the line; the pull-up takes it high
        if (!dht_wait(data, 0, 100) || !dht_wait(data, 1, 100) || !dht_wait(data, 0, 100)) {
            return false;           // sensor didn't answer (80 us low, 80 us high)
        }
        for (int i = 0; i < 40; i++) {
            if (!dht_wait(data, 1, 100)) return false;          // 50 us low gap
            int high_start = dht_timer.read_us();
            if (!dht_wait(data, 0, 100)) return false;          // 26-28 us = 0, 70 us = 1
            if (dht_timer.read_us() - high_start > 45) b[i / 8] |= 1 << (7 - i % 8);
        }
    }
    dht_timer.stop();
    if (((b[0] + b[1] + b[2] + b[3]) & 0xFF) != b[4]) return false;
    humidity = b[0];
    temp_c = b[2];
    return true;
}
// Usage: int t, h; if (dht11_read(D2, t, h)) printf("%d C, %d %%\r\n", t, h);
```

### NTC thermistor modules ("Digital Temperature Module" 37 kit L18, Starter kit L15)
- The 4-pin red module: `AO` = analog temperature, `DO` = high above a threshold set with the pot (LM393 comparator).
- Power from **3V3**. `AO` → A0–A5. NTC 10 kΩ at 25 °C, B = 3950, with a 10 kΩ series resistor.
```cpp
AnalogIn ntc(A1);
float ntc_temperature_c() {
    float x = ntc.read();                          // Arduino: ADC/1023
    if (x < 0.01f || x > 0.99f) return NAN;        // wire loose / sensor missing
    float r = 10000.0f / (1.0f / x - 1.0f);        // NTC resistance (kit's formula)
    float inv_t = logf(r / 10000.0f) / 3950.0f + 1.0f / 298.15f;  // B-parameter equation
    return 1.0f / inv_t - 273.15f;
}
```
If the reading goes **down** when you warm the sensor, your module is wired the other way round. Use `r = 10000.0f * (1.0f / x - 1.0f)` instead.

### Photoresistor (LDR) (37 kit L15, Starter kit L18)
- Pins: `-` GND, middle **3V3**, `S` → A0–A5. The module has a 10 kΩ resistor, so `read()` changes with the light.
- Check which way it goes by covering it with a finger. Map it to 0–100 % for the app.
```cpp
AnalogIn light(A0);
int light_percent() { return (int)(light.read() * 100.0f); }   // invert (100 - ...) if needed
```

### HC-SR04 ultrasonic distance (37 kit L29, Starter kit L10) ✓ tested on board
- **✓ Tested on the board on 2026-12-10** with Trig → D2 and Echo → D3, using the same logic in `firmware/src/ultrasonic/main.cpp` (`./flash.sh ultrasonic -m`). It read a steady 301–306 µs ≈ 5.2 cm.
- 2–400 cm, about 3 mm resolution. Pins: VCC → **5V**, GND, `Trig` → any digital pin (3.3 V is enough), `Echo` → **D2–D12** (it outputs 5 V, so not A0–A5).
- How it works: a 10 µs pulse on Trig, then Echo stays high for the sound's round trip. **cm = µs / 58.** Wait **≥ 60 ms** between measurements.
```cpp
DigitalOut sonar_trig(D8);
DigitalIn  sonar_echo(D7);
float sonar_distance_cm() {                 // -1 = no echo (nothing within ~5 m)
    Timer t;
    sonar_trig = 1; wait_us(10); sonar_trig = 0;
    t.start();
    while (sonar_echo == 0) { if (t.read_us() > 30000) return -1; }
    t.reset();
    while (sonar_echo == 1) { if (t.read_us() > 30000) return -1; }
    return t.read_us() / 58.0f;
}
```

### HC-SR501 PIR motion sensor (37 kit L31)
- Detects people or animals moving, up to 3–7 m (range pot) in a 110° cone. Output **high (3.3 V) = motion**. A second pot sets the hold time (3 s – 5 min), and a jumper selects **H = repeatable** (recommended) or L = single.
- Pins: VCC → **5V**, OUT → any digital pin, GND.
- **It needs about 1 minute after power-up to settle** and gives false triggers until then. After each detection it's blind for about 3 s.
- Use the `InterruptIn` + `EventQueue` pattern from section 4 (`rise` = motion started, `fall` = ended).

### GY-521 (MPU-6050) accelerometer + gyroscope (37 kit L30)
- 3-axis acceleration + 3-axis rotation + temperature over **I2C**. The module has a regulator and pull-ups, so 3V3 or 5V both work.
- Pins: VCC, GND, **SDA → D14, SCL → D15** (not A4/A5). `AD0` unconnected/low = address 0x68, high = 0x69.
- Default ranges: ±2 g → **16384 per g**, ±250 °/s → **131 per °/s**.
```cpp
I2C i2c(I2C_SDA, I2C_SCL);                  // D14, D15
const int MPU_ADDR = 0x68 << 1;             // Mbed uses 8-bit addresses

bool mpu_init() {
    char wake[2] = {0x6B, 0x00};            // PWR_MGMT_1 = 0: wake up
    return i2c.write(MPU_ADDR, wake, 2) == 0;
}

bool mpu_read(float acc_g[3], float gyro_dps[3], float &temp_c) {
    char reg = 0x3B;                        // ACCEL_XOUT_H, then 14 bytes
    char d[14];
    if (i2c.write(MPU_ADDR, &reg, 1, true) != 0) return false;  // true = repeated start
    if (i2c.read(MPU_ADDR, d, 14) != 0) return false;
    for (int i = 0; i < 3; i++) {
        acc_g[i]    = (int16_t)((d[2 * i] << 8) | d[2 * i + 1]) / 16384.0f;
        gyro_dps[i] = (int16_t)((d[8 + 2 * i] << 8) | d[9 + 2 * i]) / 131.0f;
    }
    temp_c = (int16_t)((d[6] << 8) | d[7]) / 340.0f + 36.53f;
    return true;
}
```
Lying flat, it reads about `acc = (0, 0, 1) g`. Tilt angle: `atan2f(acc_g[0], acc_g[2]) * 57.3f` degrees.

### Adafruit FLORA LSM9DS0: accelerometer + gyroscope + compass (not in the Elegoo kits) ✓ tested on board
- A round "wearable" board with **6 sew-on pads and no pins**: `3V`, `GND`, `SDA` ×2, `SCL` ×2. Use crocodile clips, or solder wires to the pads. Photos: `photos_screenshots/IMG_1481.jpeg` (git-ignored).
- **Power from 3V3 only** (`3V` → 3V3, not 5V). `SDA` → **D14**, `SCL` → **D15**, `GND` → GND. These pins are free with the BLE shield on.
- It's **two I2C devices in one chip**: accelerometer + magnetometer ("XM") at **`0x1D`**, gyroscope at **`0x6B`**. These addresses come from Adafruit's library; if the WHO_AM_I check below fails, try `0x1E` / `0x6A`. Neither clashes with the MPU-6050 or RTC (`0x68`).
- **Little-endian** data (low byte first), unlike the MPU-6050. Setting bit 7 of the register address (`| 0x80`) makes the chip auto-increment, so 6 bytes can be read at once.
- Scales at the default ranges: accelerometer ±2 g = **0.061 mg per count**, gyroscope ±245 °/s = **8.75 m°/s per count** (data at `0x28` on the gyro address), magnetometer ±4 gauss = **0.16 mgauss per count** (data at `0x08` on the XM address; enable it by writing `0xF0` to `0x24`, `0x20` to `0x25` and `0x00` to `0x26`).
- The code uses integer maths only, so it also prints correctly on Mbed OS 6, whose `printf` has no `%f`.
```cpp
I2C lsm_i2c(I2C_SDA, I2C_SCL);              // D14 = SDA, D15 = SCL
const int LSM_XM = 0x1D << 1;               // accelerometer + magnetometer (Mbed wants 8-bit addresses)
const int LSM_G  = 0x6B << 1;               // gyroscope

static bool lsm_write(int addr, char reg, char value) {
    char buf[2] = {reg, value};
    return lsm_i2c.write(addr, buf, 2) == 0;
}

static bool lsm_read(int addr, char reg, char *data, int len) {
    if (len > 1) reg |= 0x80;               // auto-increment through consecutive registers
    if (lsm_i2c.write(addr, &reg, 1, true) != 0) return false;   // true = repeated start
    return lsm_i2c.read(addr, data, len) == 0;
}

// Check the chip answers, then switch on the accelerometer and gyroscope.
bool lsm9ds0_init() {
    char id_xm = 0, id_g = 0;
    lsm_read(LSM_XM, 0x0F, &id_xm, 1);      // WHO_AM_I_XM, should be 0x49
    lsm_read(LSM_G, 0x0F, &id_g, 1);        // WHO_AM_I_G,  should be 0xD4
    printf("LSM9DS0 WHO_AM_I: XM=0x%02X (want 0x49), G=0x%02X (want 0xD4)\r\n", id_xm, id_g);
    if (id_xm != 0x49 || id_g != 0xD4) return false;
    lsm_write(LSM_XM, 0x20, 0x67);          // CTRL_REG1_XM: accelerometer 100 Hz, X/Y/Z on
    lsm_write(LSM_XM, 0x21, 0x00);          // CTRL_REG2_XM: ±2 g
    lsm_write(LSM_G, 0x20, 0x0F);           // CTRL_REG1_G: gyroscope on, X/Y/Z on
    return true;
}

// Acceleration in milli-g. Lying flat (chip up) it reads about (0, 0, +1000).
bool lsm9ds0_accel_mg(int acc_mg[3]) {
    char d[6];
    if (!lsm_read(LSM_XM, 0x28, d, 6)) return false;            // OUT_X_L_A .. OUT_Z_H_A
    for (int i = 0; i < 3; i++) {
        int16_t raw = (int16_t)((d[2 * i + 1] << 8) | d[2 * i]);   // little-endian
        acc_mg[i] = raw * 61 / 1000;                             // 0.061 mg per count
    }
    return true;
}
// Usage: if (lsm9ds0_init()) { int a[3]; lsm9ds0_accel_mg(a); printf("%d %d %d mg\r\n", a[0], a[1], a[2]); }
```
- Ideas for BLE: send the tilt or "the board was shaken" as notifications. Unlike the GY-521, it also has a compass.
- **Full driver: `firmware/motion/src/lsm9ds0.*`** (Mbed OS 6). It configures **±4 g, ±2000 °/s (0.07 °/s per count; shaking reached 449 °/s, too close to ±500), ±4 gauss** and block data updates, and reads all three sensors. The **compass calibration** (hard/soft iron) and the tilt-corrected yaw are in `orientation.cpp`. `firmware/motion/src/orientation.*` turns the readings into pitch/roll/yaw/heading. The snippet above uses the default ±2 g. **✓ Tested on board (2026-12-17):** WHO_AM_I OK, about 965 mg at rest, and the gyro/accelerometer signs agree. Pitch/roll are good. The magnetometer has a large hard-iron offset (|mag| 530–1148 mG while turning), so calibrate it before using the heading. Details: `CLAUDE.md` → `motion`.

### Sound sensor (big / small microphone) (37 kit L16)
- `AO` = microphone signal, `DO` = high when louder than the pot threshold. Power **3V3**.
- For "loudness", sample `AO` quickly (for example 200 samples) and take max − min. For "clap detected", use `DO` with `InterruptIn`. Set the threshold: turn the pot until the module's LED2 just goes off in a quiet room.

### Water level sensor (37 kit L32)
- Analog. More of the strip under water = higher value. At 5 V it outputs up to 4.2 V, which is **too much for the ADC**, so power it from **3V3**.
- Corrosion trick: power it from a GPIO and switch it on only when you measure (`DigitalOut wpow(D4); wpow = 1; thread_sleep_for(10); read; wpow = 0;`). It draws < 20 mA.

### Joystick (37 kit L23, Starter kit L12)
- `VRx` → A-pin, `VRy` → A-pin, `SW` → digital with `PullUp` (pressed = 0). Power **3V3**. It rests at about 0.5 on both axes.
```cpp
AnalogIn joy_x(A2), joy_y(A3);
DigitalIn joy_sw(D4, PullUp);
```

### DS18B20 temperature (37 kit L5)
- −55…125 °C, ±0.5 °C, 9–12 bit, up to 750 ms per conversion. Uses **1-Wire**, a single-wire bus with µs timing. The module has a 4.7 kΩ pull-up. Power 3V3, data → digital pin.
- Arduino uses `OneWire` + `DallasTemperature`. Mbed has no built-in 1-Wire, so you need a community `DS1820` library or our own driver. Pick DHT11 or the NTC unless you specifically need this one.

---

## 6. Actuators

### On-board LED and button (no wiring)
`DigitalOut led(LED1);` (= D13) and `DigitalIn button(USER_BUTTON);` (pressed = 0), or `InterruptIn button(USER_BUTTON); button.fall(...)`.

### RGB LED modules (37 kit L12, Starter kit L4)
Common cathode: `-` → GND, `R`/`G`/`B` → three PWM pins. The round module has resistors built in. **The SMD module (and a bare RGB LED) has none: put one resistor on each colour line** (values for 3.3 V in [section 8](#8-resistors-colour-code-and-led-values)). Don't put a single resistor on the common `-` wire: red would take most of the current, and mixed colours look red.

**On the board (2026-12-11):** it lights and changes colour from the phone over BLE with `firmware/ble_rgb/` (wiring R→D5, G→D6, B→D9). Check the colour order with its start-up test (red → green → blue). If the order differs, swap the wires; the colour order after the swap isn't confirmed yet.
```cpp
PwmOut red(D5), green(D6), blue(D9);
void rgb(float r, float g, float b) { red = r; green = g; blue = b; }   // 0.0 .. 1.0
```

### Active buzzer (37 kit L9, Starter kit L6)
It has its own oscillator: **on/off only** (`DigitalOut buzz(D7); buzz = 1;`). If it's too quiet at 3.3 V, drive it through a transistor from 5 V.

### Passive buzzer (37 kit L10, Starter kit L7)
Needs a frequency, so use PWM at 50 % duty. Notes: C5 523, D5 587, E5 659, F5 698, G5 784, A5 880, B5 988, C6 1047 Hz.
```cpp
PwmOut buzzer(D10);
void tone(float hz) { buzzer.period(1.0f / hz); buzzer.write(0.5f); }
void no_tone()      { buzzer.write(0.0f); }
```

### Relay module (37 kit L27, Starter kit L22)
- Coil needs **5V**. `S` → digital pin (`DigitalOut relay(D8); relay = 1;`). Contacts are rated up to 10 A / 250 VAC, but **don't switch mains in the project**: switch a 5 V lamp or fan instead.
- If it clicks unreliably with 3.3 V on `S`, the module needs a 5 V signal. Drive it through a transistor.

### SG90 servo (Starter kit L9)
- Brown = GND, red = **5V** (external supply recommended), orange = signal → a PWM pin. 50 Hz; pulse 0.5–2.5 ms ≈ 0–180°.
```cpp
PwmOut servo(D3);
void servo_init()           { servo.period_ms(20); }
void servo_angle(float deg) { servo.pulsewidth_us(500 + (int)(deg * 2000.0f / 180.0f)); }
```
Keep the servo on a timer that no other PWM needs at a different frequency (see section 2).

### LCD 1602 (37 kit L28, Starter kit L14)
Parallel HD44780 display using 6 data/control pins (RS, E, D4–D7), with RW tied to GND. Power **5V**. Set the contrast with the 10 kΩ pot on V0. 3.3 V signals from the Nucleo work. Arduino's `LiquidCrystal` is replaced on Mbed by the community `TextLCD` library, or a short 4-bit driver of our own.

### DC motor + L293D, stepper + ULN2003 (Starter kit L21, L23)
- **Never connect a motor directly to a pin.** Use the driver chip and the **external power supply module** (common GND).
- L293D: `EN1` ← `PwmOut` (speed), `IN1`/`IN2` ← two `DigitalOut`s (direction: 1/0 or 0/1). Pin 16 = 5 V logic, pin 8 = motor supply.
- 28BYJ-48 stepper + ULN2003 board: `IN1`–`IN4` ← four `DigitalOut`s, stepped through the 8-step half-step sequence with about 2 ms between steps. One revolution takes about 4096 half-steps. Powered from 5 V.

---

## 7. The other kit modules (quick reference)

They're all simple digital or analog modules that work with the section 4 patterns. "Active low" means the output is 0 when it triggers.

| Module (37 kit lesson) | Output | Notes |
|---|---|---|
| Button (L6) | digital | Built-in 10 kΩ resistor |
| Shock / tilt / tap switches (L7), Starter kit tilt ball (L8) | digital | Bouncy contacts: debounce in software |
| IR receiver 1838 + IR emitter (L8, Starter kit L13) | digital pulses | 38 kHz remote codes (NEC/RC5). Needs an IR-decoding library or a timing decoder. The emitter needs a 38 kHz PWM carrier |
| Laser (L11), 7-colour flash LED (L22), two-colour LED (L14) | output | Two-colour LED: add about 220 Ω per colour |
| Photo-interrupter (L13) | digital | High when the slot is blocked |
| Reed switch (L17), linear Hall (L19) | AO + DO | Magnet detection, threshold pot |
| Flame (L20) | AO + DO | IR 760–1100 nm, up to about 1 m, 60° |
| Touch (L21) | AO + DO | Noisy (50 Hz mains hum) |
| Line tracking (L24) | digital, active low | About 1 cm, black/white surface |
| Obstacle avoidance (L25) | digital, **active low** | 2–40 cm, two pots; `EN` jumper fitted = always on |
| Rotary encoder (L26) | CLK, DT, SW | `InterruptIn` on CLK; direction = DT ≠ CLK → +1, else −1. Use `PullUp` on SW |
| RTC DS1307 / DS3231 (L33) | I2C **0x68** | **Same address as the MPU-6050.** Set the GY-521's AD0 high (→ 0x69) to use both. You may not need it: the STM32 has a built-in RTC (`set_time()` / `time()`), and the phone can send the current time over BLE |
| 4×4 keypad (L34) | 8 pins (4 rows, 4 columns) | Scan: drive one row low at a time and read the columns with `PullUp` |
| 74HC595 + 7-segment displays (Starter kit L16, L19, L20) | 3 pins (data, clock, latch) | Shift register: more outputs from 3 pins |

---

## 8. Resistors: colour code and LED values

### Reading the colour bands
| black | brown | red | orange | yellow | green | blue | violet | grey | white |
|---|---|---|---|---|---|---|---|---|---|
| 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |

- **4 bands:** digit, digit, **multiplier** (the number of zeros to add: black ×1, brown ×10, red ×100, orange ×1 k, yellow ×10 k, green ×100 k; gold ×0.1), then **tolerance** (gold ±5 %, silver ±10 %, brown ±1 %, red ±2 %). The tolerance band is usually a bit apart from the others: start reading at the other end. Gold often looks yellow-brown.
- **5 bands** (the blue-body 1 % resistors in Elegoo kits): digit, digit, digit, multiplier, tolerance.
- Examples: red-red-brown-gold = 22 × 10 = **220 Ω** · brown-black-red-gold = 10 × 100 = **1 kΩ** · red-green-red-gold = 25 × 100 = **2.5 kΩ** (2.2 kΩ = red-red-red, 2.7 kΩ = red-violet-red are the common ones) · 5-band red-red-black-black-brown = 220 × 1 = **220 Ω**.
- When unsure, a **multimeter on Ω** gives the real value.

### LED resistors on the Nucleo (3.3 V pins)
**R = (3.3 V − LED voltage) / current.** Aim for about **10 mA**. An STM32 pin can give at most 25 mA, so stay well below that.

| LED colour | Forward voltage | Use | Current |
|---|---|---|---|
| Red | ~2.0 V | **150 Ω** (120 Ω also fine) | ~9 mA |
| Green (modern, bright) | ~3.0 V | **47 Ω** (33–68 Ω) | ~5–10 mA |
| Blue / white | ~3.0 V | **47 Ω** (33–68 Ω) | ~5–10 mA |
| Yellow / orange | ~2.1 V | **120–150 Ω** | ~9 mA |

- **Green and blue need small resistors at 3.3 V**, because they use about 3 V themselves, leaving only about 0.3 V for the resistor. That's also why they look dimmer than red. (On a 5 V Arduino, the kit lessons use 150–220 Ω for every colour.)
- **Safe compromises:** 100 Ω on every colour (red brighter), or 220 Ω on every colour (very safe, green/blue dim).
- **Never go below** about 100 Ω on red or about 33 Ω on green/blue, and never connect an LED with **no** resistor.
- **Too big is safe, just dim:** with 2.5 kΩ, red gets about 0.5 mA (dim) and green/blue about 0.1 mA (barely visible).
- **One resistor per colour** for RGB LEDs (see the RGB section). If white looks reddish, use a bigger resistor on red, or lower red in software (for example `A0FFFF` instead of `FFFFFF`).

## Verified

- **Compiles:** every C++ snippet in this file was compiled together for the NUCLEO-F401RE with this project's `platformio.ini` (Mbed OS 5.15.6) on 2026-12-10 (re-checked 2026-12-16 with the LSM9DS0 section added), with no errors or warnings in our code. The LSM9DS0 code was also compiled on **Mbed OS 6.17** (2026-12-16). The LSM9DS0 hasn't been tried on the board yet: run `lsm9ds0_init()` first, because its WHO_AM_I check confirms the I2C addresses.
- **Runs in Renode:** the snippets ran in the simulator without crashing. `printf` with floats works, and the DHT11 and HC-SR04 code **time out cleanly** when no sensor is connected (they return `false` / `-1` instead of hanging).
- **Not checked yet:** values from real sensors. Renode's ADC always reads 0, so the `ADC_TEMP`, NTC and LDR maths haven't been checked against real readings. On the board, only the HC-SR04 has been tested so far. When another sensor works there, add "✓ tested on board" next to it.
