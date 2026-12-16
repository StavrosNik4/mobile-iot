# BLE RGB program (`firmware/ble_rgb/`)

Write a colour from **nRF Connect** and an external **RGB LED module** shows it. Mbed OS 6, X-NUCLEO-IDB05A1 shield, same setup as [`../ble/`](../ble/README.md). The board advertises as **`IoT-RGB`**.

## Wiring

Use the **round RGB LED module** from the 37-sensor kit: it has resistors built in. The SMD module has none, so if you use it, put a ~220 Ω resistor in series on each colour.

| Module pin | Nucleo pin |
|---|---|
| `R` | **D9** |
| `G` | **D6** |
| `B` | **D5** |
| `-` (common) | **GND** |

- The pins are labelled on the module. These three pins are free: the BLE shield uses D3, D7, D11, D12, A0 and A1.
- The X-NUCLEO-IDB05A1 has **Arduino sockets on top** (confirmed by the lab photos), so plug the wires straight into the **shield's** D5/D6/D9/GND sockets: D5 and D6 are the 6th and 7th sockets of CN9 (D0–D7), and D9 is the 2nd socket of CN5 (D8–D15). Alternatively, use the Nucleo's long side headers (ST morpho): D5 = **PB4**, D6 = **PB10**, D9 = **PC7**.
- Plug the wires in with the USB unplugged.

## Run

```sh
cd firmware
./flash.sh ble_rgb -m
```

At start-up the LED flashes **red → green → blue**, which checks the wiring without a phone, and then stays **purple** (the default colour, `800080`) until the phone writes a new one. Reading the characteristic before any write returns `80 00 80`. To change the default, edit `DEFAULT_COLOR` in `src/main.cpp`. Then the serial shows `BLE initialized` and `Advertising as "IoT-RGB"`.

## nRF Connect

1. SCANNER → SCAN → **`IoT-RGB`** → CONNECT.
2. Open the **Unknown Service** `0000b000-…`. It has one characteristic, `0000b001-…`, described as `Color (RRGGBB)`.
3. Tap **↑ (write)**, choose **BYTE ARRAY**, type **6 hex digits = 3 bytes**, and SEND:

| Type | Colour |
|---|---|
| `FF0000` | red |
| `00FF00` | green |
| `0000FF` | blue |
| `FFFFFF` | white |
| `FFFF00` | yellow |
| `800080` | purple |
| `FF4000` | orange |
| `100010` | dim purple (low values = dimmer) |
| `000000` | off |

The serial prints every colour, for example `Color R=255 G=0 B=0 (hex FF0000)`. Anything other than exactly 3 bytes is rejected with an error. Tap **↓ (read)** to read the current colour back.

## Troubleshooting

| Problem | Fix |
|---|---|
| The start-up test shows the wrong colours, e.g. green when it should be red | Two wires are swapped. Check R→D9, G→D6, B→D5, or swap the pins in `src/main.cpp` (`PwmOut red(...)` etc.) to match your wiring. |
| Colours are inverted (`FF0000` gives cyan, `000000` is white) | Your module is **common anode**: move its common pin from GND to **3V3**, and set `COMMON_ANODE = true` in `src/main.cpp`. |
| Green/blue are dim | Normal at 3.3 V (green and blue LEDs need about 3 V). Red is the brightest. |
| Nothing lights, not even the start-up test or the purple default | Check the `-` pin is on GND and the wires sit in D5/D6/D9 (not A5/A6). |

## GATT table

| Characteristic | UUID | Properties | Value |
|---|---|---|---|
| (service) | `0000b000-74c5-4dc0-aeb0-3b8180d4be95` | | |
| Color | `0000b001-74c5-4dc0-aeb0-3b8180d4be95` | read, write (authorized: exactly 3 bytes) | R, G, B, one byte each, 0–255 |

In Kotlin the app writes `byteArrayOf(0xFF.toByte(), 0x00, 0x00)` for red.
