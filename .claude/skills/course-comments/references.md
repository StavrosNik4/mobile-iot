# Verified course references

Every page below was **checked in the PDFs in `slides/`** (2026-12-09 … 12-18). Cite only these, or new ones you've checked yourself (and then add them here).

Tag format: `[L<lecture> p.<page>]` for lectures, `[P<NN>]` for practical classes.

## Lectures

| Tag | Topic on that page |
|---|---|
| `[L1 p.2]` | Course program: IoT + mobile programming; C for embedded ARM microcontrollers; firmware that acquires sensor data, controls actuators and interacts with mobile apps |
| `[L1 p.7]` | Smart objects: give information about themselves, sense, act on the environment, process data |
| `[L1 p.8]` | IoT system part 1: **sensors/devices** (a smartphone is a device with many sensors) |
| `[L1 p.9]` | IoT system part 2: **connectivity** (Wi-Fi, **Bluetooth**, cellular, LPWAN…; trade-offs between power, range and bandwidth) |
| `[L1 p.10]` | IoT system part 3: **data processing** (simple range checks up to computer vision) |
| `[L1 p.11]` | IoT system part 4: **user interface** (alerts, an app to check the system, the user acting on the system) |
| `[L2 p.3]` | Kotlin: `main` entry point, `println` |
| `[L2 p.4-5]` | Kotlin: `val`/`var`, type inference, top-level variables |
| `[L2 p.6]` | Kotlin: functions, `fun`, return types, `Unit` |
| `[L2 p.7-18]` | Kotlin data types: integer/unsigned (p.8), floating point (p.9), Char (p.10), Boolean (p.11), String (p.12-15), arrays (p.16-17), conversions `toInt()`… (p.18) |
| `[L2 p.19-22]` | Kotlin operators (arithmetic, assignment, comparison, logical) |
| `[L2 p.23-26]` | `if`/`else` (also as an expression, p.25), `when` (p.26) |
| `[L2 p.27-30]` | Loops: `while`, `break`/`continue`, `for` over ranges, `in` |
| `[L2 p.31-32]` | Classes, primary constructor properties |
| `[L2 p.33]` | Lists: `List` vs `MutableList` |
| `[L3 p.12-13]` | UI: Views and **ViewGroups**, ConstraintLayout |
| `[L3 p.14-16]` | Unit tests: `@Test`, JUnit assertions (`assertEquals`, `assertTrue`, …) |
| `[L3 p.17]` | **RecyclerView**: item, Adapter, ViewHolders |
| `[L3 p.18-19]` | **Intents**: explicit vs implicit |
| `[L4 p.2-7]` | HTTP: client–server, requests/responses, URL parts, methods GET/POST/PUT/DELETE, status codes |
| `[L4 p.8-9]` | REST |
| `[L4 p.10]` | **BLE** vs Classic Bluetooth: low power, similar range |
| `[L4 p.11]` | BLE vs Classic comparison table (range, data rates, power, security AES-128 CCM, no voice) |
| `[L4 p.12-13]` | BLE **discovery/advertising**: 3 channels (37/38/39), advertising interval + random delay, scan window/interval |
| `[L4 p.14]` | **GATT** roles and terms: client, server, **characteristic**, **service**, **descriptor** |
| `[L4 p.15]` | Attributes and **UUIDs**; the SIG base `xxxxxxxx-0000-1000-8000-00805F9B34FB`; custom random UUIDs |
| `[L4 p.16]` | GATT discovery commands; **notifications vs indications** (the server pushes values, so the client doesn't poll) |
| `[L4 p.17]` | The BLE protocol stack: PHY, LL, HCI, L2CAP, ATT, SMP, GATT, GAP |
| `[L4 p.18]` | Connection set-up: `ADV_IND` → `CONNECT_REQ`/`CONNECT_RSP`; GAP central/peripheral = GATT client/server |
| `[L5 p.2]` | Embedded device: hardware + software for one dedicated task |
| `[L5 p.3]` | Embedded system blocks: **sensor**, **A-D converter**, processor, D-A converter, **actuator** |
| `[L5 p.5]` | Harvard vs von Neumann architecture |
| `[L5 p.7]` | Microcontroller: CPU + memory + programmable I/O peripherals; edge devices in IoT |
| `[L5 p.8]` | Microcontroller features: CPU, RAM, Flash, **digital I/O pins**, **UART**, **I²C**/SPI/CAN, **timers**/counters/**PWM**/watchdog, clock, **ADC**/DAC, in-circuit debugging |
| `[L5 p.9]` | Programming microcontrollers in **C** (and other high-level languages) |
| `[L5 p.10]` | Architectures: **ARM Cortex-M** for microcontrollers; STMicroelectronics STM32 |
| `[L5 p.13]` | DSP: measuring, **filtering** and compressing real-world signals |
| `[L5 p.14]` | DSP operations (multiply–accumulate, convolution for filtering); **fixed-point** arithmetic, saturation |

## Practical classes (all Android/Kotlin)

| Tag | Topic |
|---|---|
| `[P01]` | First app: layout editor, ConstraintLayout, TextView, ImageView, drawables |
| `[P02]` | Dice Roller: Kotlin class, `Button`, `setOnClickListener`, `Toast`, `findViewById` |
| `[P03]` | JUnit unit tests (`@Test`, `assertTrue`) |
| `[P04]` | Lemonade app: state transitions with TextView + ImageView |
| `[P05]` | Classes and **inheritance**: `abstract`/`open` classes, `override`, `with` |
| `[P06]` | Tip Time part 1: XML layout (EditText, RadioGroup, Switch), string resources |
| `[P07]` | Tip Time part 2: **View Binding**, click listeners, `toDoubleOrNull`, `NumberFormat` |
| `[P08]` | Lists: `List`, `MutableList`, loops, `vararg` |
| `[P09]` | **RecyclerView** part 1: **data class**, a data-source class, Adapter + ViewHolder |
| `[P10]` | RecyclerView part 2: images, `@StringRes`/`@DrawableRes`, MaterialCardView, themes |
| `[P11]` | Collections (sets, maps), **lambdas**, higher-order functions (`filter`, `map`, `sortedWith`) |
| `[P12]` | Words app: **explicit and implicit Intents**, `putExtra`, **companion objects** |
| `[P13]` | **Fragments**, Navigation component, Safe Args, `arguments?.let {}` |
| `[P14]` | **Threads** (shared data, unpredictable behaviour) and **coroutines** (`launch`, `async`/`await`, `runBlocking`, `suspend`) |
| `[P15]` | Internet data: Retrofit, Moshi, **ViewModel + LiveData**, `viewModelScope.launch`, try/catch, INTERNET permission |
| `[P16]` | Images from the internet: Coil, data binding adapters, `?.let` |

The full list of what each practical teaches is in `docs/slides.md` ("Allowed toolset").
