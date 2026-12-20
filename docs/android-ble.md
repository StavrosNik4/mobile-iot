# Android BLE: the course starter app, and how we'll use it

Reviewed 2026-12-17 so that we know what to reuse when we build our app in `mobile/`.

**What it is:** **`ble-starter-android/ble-starter-android-master/`** (repo root, git-ignored since 2026-12-20, so local only; get it from the course page if missing; third-party reference code, don't edit it in place), Punch Through's *Android BLE Starter App*, the course's Android BLE example. It's the companion to their "Ultimate Guide to Android BLE Development". Licence: **Apache 2.0** (copyright 2024 Punch Through Design LLC).

**What it does:** scan → tap a device → connect → a "BLE playground" screen that lists every characteristic and lets you read, write (hex), toggle notifications and request an MTU. That's roughly nRF Connect in about 1500 lines of Kotlin.

---

## 1. How it's built

| File | Role | Course topic? |
|---|---|---|
| `MainActivity.kt` | **Scan screen:** permission flow, "Bluetooth on?" prompt, `BluetoothLeScanner`, scan results in a `RecyclerView`. Tapping a result calls `ConnectionManager.connect()`. | RecyclerView, View Binding |
| `ScanResultAdapter.kt` | RecyclerView adapter: name, MAC, RSSI; click lambda → connect | RecyclerView + Adapter/ViewHolder ✓ |
| `BleOperationsActivity.kt` | **"Playground" screen** for one device: characteristic list, dialogs to read/write/notify, a log `TextView`. Gets the `BluetoothDevice` through an **explicit Intent extra**. | Intents ✓, View Binding ✓ |
| `CharacteristicAdapter.kt` | RecyclerView adapter for the characteristics | ✓ |
| `PermissionsHelper.kt` | `Context.hasRequiredBluetoothPermissions()` and `Activity.requestRelevantBluetoothPermissions()`, with rationale dialogs | not in the course (needed anyway) |
| **`ble/ConnectionManager.kt`** | **The BLE engine.** A singleton `object` that owns the `BluetoothGattCallback`, a map device → `BluetoothGatt`, and the **operation queue** | not in the course (the heart of the BLE code) |
| `ble/BleOperationType.kt` | A sealed class with one type per queued operation: `Connect`, `Disconnect`, `CharacteristicRead/Write`, `DescriptorRead/Write`, `Enable/DisableNotifications`, `MtuRequest` | Kotlin sealed/data classes |
| `ble/ConnectionEventListener.kt` | A class of nullable lambdas (`onConnectionSetupComplete`, `onDisconnect`, `onCharacteristicChanged`, `onCharacteristicRead/Write`, `onNotificationsEnabled/Disabled`, `onMtuChanged`, …) that the screens fill in | lambdas ✓ |
| `ble/BleExtensions.kt` | Helpers: `isReadable/isWritable/isNotifiable/…`, `findCharacteristic(uuid)`, `printGattTable()`, `CCC_DESCRIPTOR_UUID` (0x2902), and **Android 13 compatibility**: `executeWrite()` calls the new `writeCharacteristic(char, value, type)` / `writeDescriptor(desc, value)` on API 33+ and the deprecated ones below | |

**UI and setup:** XML layouts + **View Binding** (`buildFeatures { viewBinding true }`), `AppCompatActivity`, ConstraintLayout, RecyclerView, AlertDialogs. That's the course's toolkit, so this starter is a strong reason to use **XML Views, not Compose**, for our app. The decision is still the user's.

**Build:** Groovy Gradle, AGP 8.3.1, Kotlin 1.9, JDK 17, minSdk 21, compile/target 34.
- **Dependencies:** `appcompat 1.6.1`, `core-ktx`, `constraintlayout 2.1.4`, `recyclerview 1.3.2`, **`timber 4.7.1`** (logging), plus a ktlint task.
- **Our `mobile/`** uses AGP 9, Gradle Kotlin DSL, a version catalog, minSdk 24 and target 37. **Copy code, never its Gradle files.**

---

## 2. The important mechanisms

### The operation queue (`ConnectionManager`)
Android's GATT can only do **one operation at a time**. A second `readCharacteristic()` before the first one's callback is simply dropped. The starter solves it like this:
- Every public call (`connect`, `readCharacteristic`, `writeCharacteristic`, `enableNotifications`, `requestMtu`, …) only **enqueues** a `BleOperationType`.
- `doNextOperation()` starts **one**, held in `pendingOperation`.
- The matching `BluetoothGattCallback` method (`onCharacteristicRead`, `onCharacteristicWrite`, `onDescriptorWrite`, `onMtuChanged`, `onServicesDiscovered`, …) calls **`signalEndOfOperation()`**, which starts the next one.
- **Notifications** (`onCharacteristicChanged`) are not operations: they don't touch the queue.

### The connection sequence
1. `connect(device)`: queue `Connect` → `device.connectGatt(context, autoConnect = false, callback)`.
2. `onConnectionStateChange(CONNECTED)`: store the gatt, then `discoverServices()`, posted to the main thread.
3. `onServicesDiscovered`: log the GATT table, **automatically queue `requestMtu(517)`**, tell listeners `onConnectionSetupComplete(gatt)`, and end the `Connect` operation.
4. Any error status (often **133**) or `DISCONNECTED`: `teardownConnection()` → `gatt.close()` → listeners get `onDisconnect`.

### Notifications (what we need for orientation data)
`enableNotifications(device, characteristic)` → `setCharacteristicNotification(char, true)` **and** writes `ENABLE_NOTIFICATION_VALUE` (`01 00`) to the **CCCD 0x2902**. Then every update arrives in `onCharacteristicChanged(device, characteristic, value)`. The starter handles both the API 33+ overload (value passed in) and the deprecated one (`characteristic.value`).

### Listeners
- **Register:** `ConnectionManager.registerListener(listener)`, unregister in `onPause`/`onDestroy`.
- **The manager keeps only `WeakReference`s**, so the screen must keep a **strong reference** (the starter uses `private val connectionEventListener by lazy { ConnectionEventListener().apply { … } }`). A listener created inline would be garbage-collected, and events would silently stop.

### Permissions (`PermissionsHelper.kt` + `AndroidManifest.xml`)
- **Manifest:**
  - `BLUETOOTH`, `BLUETOOTH_ADMIN`, `ACCESS_COARSE/FINE_LOCATION` with `maxSdkVersion="30"`
  - `BLUETOOTH_SCAN` with `usesPermissionFlags="neverForLocation"`, plus `BLUETOOTH_CONNECT`
  - `<uses-feature android:name="android.hardware.bluetooth_le" android:required="true"/>`
- **At runtime:** API 31+ asks for `BLUETOOTH_SCAN` + `BLUETOOTH_CONNECT`; older versions ask for `ACCESS_FINE_LOCATION`.
  - If the user declined once, it shows a rationale dialog first.
  - "Permanently denied" (declined and `shouldShowRequestPermissionRationale` is false) sends the user to the app's settings page.
- **It uses the older `ActivityCompat.requestPermissions` + `onRequestPermissionsResult`** (deprecated but working). The modern equivalent is `registerForActivityResult(RequestMultiplePermissions())`.
- **"Bluetooth is off"** is handled with `registerForActivityResult(StartActivityForResult())` + `BluetoothAdapter.ACTION_REQUEST_ENABLE`, checked in `onResume`.

---

## 3. Gotchas we must handle in our app

1. **Callbacks arrive on a background (binder) thread.** The starter wraps UI updates in `runOnUiThread`. We'll use **`LiveData.postValue()` from a ViewModel**, the course pattern; never `.value =` from a BLE callback.
2. **The scan has no filter:** `startScan(null, …)` lists every BLE device around (a lot in a lab).
   - **Our firmware only advertises its *name*** (flags + `IoT-Nucleo` / `IoT-RGB`), **not the service UUID**.
   - So either filter by name (`ScanFilter.Builder().setDeviceName("IoT-Motion")`, or check `result.device.name` in the callback),
   - or, **better, make `motion_ble` advertise its 128-bit service UUID in the *scan response*** (the 31-byte advertising packet is too small for flags + name + 16-byte UUID), and filter with `setServiceUuid(ParcelUuid(SERVICE_UUID))`.
3. **No timeout per operation.** If a callback never comes (for example a disconnect mid-operation), the queue stalls forever. That's acceptable for a demo; the "reset" is a disconnect and reconnect.
4. **`onConnectionSetupComplete` runs on the binder thread.** Starting an Activity from there works, but touching views doesn't.
5. **The automatic MTU 517 request** after discovery is harmless. Our packets are tiny (6 bytes of orientation), which fit in the default 20-byte payload, and if BlueNRG-MS refuses a bigger MTU, the default stays.
6. **A single board at a time** is the realistic case: `ConnectionManager` supports many devices, but our app only needs one.
7. **`BluetoothDevice.name` needs `BLUETOOTH_CONNECT` on API 31+** (the adapter checks `hasRequiredBluetoothPermissions()` first).
8. **`onBackPressed()`** is deprecated on new APIs (`OnBackPressedDispatcher`); it still works.
9. **Logging:** the starter uses **Timber**. For our app, plain `android.util.Log` is enough, which means one less dependency to explain.

---

## 4. Plan for our app (`mobile/`, `IoT-Motion`)

**Reuse (copied and adapted, with the licence header kept):**
- **The `ble/` package** (`ConnectionManager`, `BleOperationType`, `ConnectionEventListener`, `BleExtensions`), almost unchanged. Replace Timber with `Log`.
- **`PermissionsHelper.kt`.**
- **The scan flow and `ScanResultAdapter`** from `MainActivity`, plus a filter for our device (gotcha 2).

**Write ourselves (course patterns):**
- **`MotionViewModel`:**
  - `MutableLiveData`s for connection state, pitch/roll/yaw and score.
  - It registers a `ConnectionEventListener`, kept as a strong reference in the ViewModel.
  - Decoding with `postValue`: orientation = **3 × int16 little-endian, hundredths of a degree** → `(b[1].toInt() shl 8) or (b[0].toInt() and 0xFF)` per value, `/ 100.0`.
  - Unit-test the decoding with JUnit (course topic).
- **Screens:** our own instead of `BleOperationsActivity`. Either **Activities with explicit Intents**, like the starter (course topic), or Fragments + Navigation (also course). Screens:
  1. **Scan**
  2. **Live data + command buttons** (zero yaw, recalibrate, compass calibration → writes to the Command characteristic)
  3. **Game:** tilt → ball, with LED/beep feedback writes.
- **Writes** go through `ConnectionManager.writeCharacteristic` (it picks write-with-response or without from the characteristic's properties).

**Gradle (translate into `libs.versions.toml` + `build.gradle.kts`):** `appcompat`, `constraintlayout`, `recyclerview`, `material` (for an XML Material theme), the lifecycle **ViewModel/LiveData** KTX libraries, `viewBinding = true`. Drop Compose if we go XML.

**Licence (Apache 2.0) for code we copy:** keep the copyright/licence header in each copied file, add a line "Modified by … for mobile-iot" where we change it, and keep a note in our README crediting Punch Through. That's also good to say at the exam: what's ours and what's adapted.

**Before writing app code, test the starter itself** on the lab phone against `firmware/ble` (`IoT-Nucleo`). It's a 2-minute check that the phone, permissions and board work together. Build the starter in Android Studio from its own folder: it has its own Gradle wrapper and needs JDK 17.
