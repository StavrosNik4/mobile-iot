# BLE test program (`firmware/ble/`) ✓ tested on board

**✓ Tested on 2026-12-11** with the X-NUCLEO-IDB05A1 and nRF Connect: LED write, button notifications and temperature notifications all work.

A small **Bluetooth Low Energy** test for the **NUCLEO-F401RE + X-NUCLEO-IDB05A1** shield. The board advertises as **`IoT-Nucleo`**. With the **nRF Connect** app you can:
- switch the green LED on and off from the phone (phone → board),
- get a notification when you press the blue button (board → phone),
- watch the chip's temperature update every second (a real sensor value over BLE).

It's based on the lab example `BLE_GattServer_CharacteristicUpdates` (same Mbed BLE API), but written as one self-contained file: [`src/main.cpp`](src/main.cpp).

> **Mbed OS 6, separate project.** The shield's driver (`BlueNRG_MS`) only exists in Mbed OS 6, so this folder is its own PlatformIO project on **Mbed OS 6.17**. That's the version closest to the lab example's 6.16 that PlatformIO offers. The other programs (`blink`, `ultrasonic`) stay on Mbed OS 5. Here OS 6 APIs such as `1000ms` are fine. For the final project, BLE and the sensors have to end up in one program on one OS version.

## Hardware

1. Unplug the Nucleo from USB.
2. Plug the **X-NUCLEO-IDB05A1** on top of the Nucleo's Arduino headers (the pins line up only one way).
3. Plug the USB back in.

No other wiring is needed. The program only uses things on the Nucleo itself: LED LD2, button B1, and the chip's temperature sensor.

**The shield takes these pins: D3 (SPI clock), D7 (reset), D11, D12, A0 (interrupt), A1 (chip select).** Don't wire sensors to them while the shield is on. The ultrasonic program's Echo wire is on D3, so unplug it, or move it to D4 when combining the two later. D13 (the green LED) stays free, because this shield uses D3 for its clock instead.

## GATT table

This is the contract between the board and any phone app. Copy it exactly into the Android app.

**The board is the GAP Peripheral / GATT Server, and the phone is the GAP Central / GATT Client.**

Service **`0000a000-74c5-4dc0-aeb0-3b8180d4be95`**:

| Characteristic | UUID | Properties | Value | Meaning |
|---|---|---|---|---|
| LED | `0000a001-74c5-4dc0-aeb0-3b8180d4be95` | Read, Write | 1 byte | `01` = LD2 on, `00` = off. Anything else is rejected. |
| Button | `0000a002-74c5-4dc0-aeb0-3b8180d4be95` | Read, Notify | 1 byte | `01` = B1 pressed, `00` = released |
| Temperature | `0x2A6E` (standard SIG "Temperature") | Read, Notify | 2 bytes, **int16 little-endian** | Hundredths of °C: `2860` = 28.60 °C. Sent every 1 s. |

Each characteristic also has a **User Description** descriptor (`0x2901`) holding its name. The two notify characteristics get a **CCCD** (`0x2902`) automatically: the phone writes `01 00` to it to subscribe.

## Test it with nRF Connect

**Phone:** install **nRF Connect for Mobile** (Nordic Semiconductor, free). Turn on Bluetooth. On Android 11 and older, also turn on Location, because Android requires it for BLE scans.

1. **Flash and watch the serial console** (from `firmware/`):
   ```sh
   ./flash.sh ble -m
   ```
   Expected output:
   ```
   === BLE test program (IoT-Nucleo) ===
   BLE initialized
   Advertising as "IoT-Nucleo" - scan for it in nRF Connect
   ```
   Every 5 s it also prints `Temperature: 31.25 C (sent as 3125)`. Keep this window open: it shows what the board sees during the next steps.

2. **Scan:** in nRF Connect, open the **SCANNER** tab and tap **SCAN**. Find **`IoT-Nucleo`**; typing `IoT` in the filter helps in a busy lab. Tap **CONNECT**.
   - Serial: `Connected (the phone is now the GATT client)`

3. **Find the service:** the device's tab lists *Generic Access*, *Generic Attribute* and an **Unknown Service** with UUID `0000a000-74c5-…`. Tap it to expand it. You should see three characteristics:
   - two *Unknown Characteristics* (`…a001…` and `…a002…`),
   - one **Temperature** (`0x2A6E`).

   Under each one, the **Characteristic User Description** descriptor holds its name (`LED`, `Button`, `Temperature`). Tap its read arrow (↓) if the text isn't shown.

4. **LED (phone → board):** on the `…a001…` characteristic, tap the **write arrow (↑)**. Choose **BYTE ARRAY** (hex), type **`01`** and tap **SEND**.
   - The green LED turns **on**. Serial: `LED ON (written by the phone)`.
   - Send **`00`** and it turns off.
   - Send `02` or `0101` and the write is **rejected**: nRF Connect shows an error, and the serial says `LED write rejected`. This is the write authorization at work.
   - Tap the read arrow (↓) to read the current value back.

5. **Button (board → phone, notifications):** on the `…a002…` characteristic, tap the **notify icon** (three down-arrows) to subscribe.
   - Serial: `Notifications ON for Button`
   - Press and hold the **blue B1 button**: the value changes to `0x01`. Release it: `0x00`. Serial: `Button pressed` / `Button released`.
   - Tap the icon again to unsubscribe (`Notifications OFF for Button`).

6. **Temperature (sensor data):** on **Temperature**, tap the notify icon. The value updates **every second**.
   - nRF Connect knows `0x2A6E`, so it may show the value decoded, for example `28.60 °C`.
   - If it shows raw bytes such as `(0x) 2C-0B`, decode by hand. It's little-endian, so swap the bytes: `0x0B2C` = 2860 → **28.60 °C**.
   - Put a finger on the STM32 chip (the big square chip in the middle of the Nucleo). The value should slowly rise.

7. **Disconnect:** tap **DISCONNECT** in nRF Connect.
   - Serial: `Disconnected`, then `Advertising as "IoT-Nucleo"` again. You can reconnect straight away.

If all 7 steps work, BLE works in both directions. Mark it **✓ tested on board** in `CLAUDE.md` (BLE section) and in this file.

## Reading the values (nRF Connect and the Android app)

nRF Connect shows the bytes **in the order they arrive**, in hex. Hex digits go 0–9 then A–F (10–15), and each pair is one byte (0–255).

- **LED / Button:** one byte. `01` = 1, `00` = 0.
- **Temperature:** two bytes, **little-endian** (low byte first). **Swap them**, then convert:
  ```
  nRF Connect shows   BF 08        (or 0xBF08 / BF-08)
  swap the bytes      0x08BF
  hex → decimal       08 × 256 + BF  =  8 × 256 + 191  =  2239
  hundredths of °C    2239 / 100     =  22.39 °C
  ```
  Reading it unswapped (`0xBF08` = 48904 → 489 °C) is the classic mistake. The serial console prints the same value in decimal every 5 s (`Temperature: 22.39 C (sent as 2239)`) to compare.

The same in **Kotlin** for the Android app (`Byte` is signed, hence `and 0xFF`):
```kotlin
fun ledOrButton(bytes: ByteArray): Int = bytes[0].toInt() and 0xFF          // 0 or 1

fun temperatureCelsius(bytes: ByteArray): Double {
    val raw = (bytes[1].toInt() shl 8) or (bytes[0].toInt() and 0xFF)    // int16, little-endian
    return raw / 100.0                                                   // hundredths of °C
}
// temperatureCelsius(byteArrayOf(0xBF.toByte(), 0x08)) == 22.39
// LED write: byteArrayOf(1) = on, byteArrayOf(0) = off
```

## Troubleshooting

| Problem | Likely cause / fix |
|---|---|
| Serial says `BLE init FAILED` | The shield isn't seated properly, or it's not an IDB05A1. The newer IDB05A2/IDB06A1 boards use BlueNRG-2: in `mbed_app.json`, change `BlueNRG_MS` to `BlueNRG_2`. |
| Serial shows nothing | Press the black RESET button. The console runs at 9600 baud (`./flash.sh ble -m` sets that). |
| `IoT-Nucleo` doesn't appear in the scan | Check the serial says `Advertising as…`. Turn Bluetooth (and Location on older Android) on, scan again, and use the name filter. Only one phone can be connected at a time, so disconnect the other one. |
| LED write rejected | Send exactly **one byte in hex** (`01` / `00`), not the text "1". |
| Button / temperature value never changes | You didn't subscribe: tap the three-arrow notify icon first. The serial should say `Notifications ON for …`. |
| Temperature looks a few °C too high | Normal: it's the **chip's** temperature, which runs warmer than the room, with about ±1.5 °C of factory offset. It's for demos, not a thermometer. |
| `./flash.sh ble --sim` refuses | Expected: Renode can't simulate the shield. BLE only runs on the real board. |

## Building in Mbed Studio (the lab PCs)

`src/main.cpp` is plain Mbed OS 6 code with no extra libraries. Open the lab example `BLE_GattServer_CharacteristicUpdates` in Mbed Studio, replace its `source/main.cpp` with ours and its `mbed_app.json` with ours, and build for NUCLEO_F401RE. (Not tried in Mbed Studio yet. The program only uses APIs that the lab example also uses, plus `AnalogIn`, `InterruptIn` and `DigitalOut`.)

## Files

| File | Purpose |
|---|---|
| `src/main.cpp` | The program: GATT service, advertising, LED / button / temperature |
| `platformio.ini` | Separate project: same board and toolchain as `firmware/`, but `framework-mbed @ 6.61700.231105` (Mbed OS 6.17.0) |
| `mbed_app.json` | Turns on BLE + the BlueNRG-MS shield driver for NUCLEO_F401RE (from the lab example). Serial at 9600 baud. |

`../scripts/py3_compat.py` is reused, so the Mbed build tools run on Python 3.13.
