# Mobile: Android app

The phone side of the project. It will show data from the NUCLEO-F401RE board and control it. How the app connects to the board is not decided yet.

> Status: this is still the Android Studio **Empty Compose Activity** template, which shows one "Hello" screen.

- Package: `com.example.iot_project`
- Language: Kotlin
- minSdk 24, compile/target SDK 37
- AGP 9 (with built-in Kotlin), Gradle Kotlin DSL, version catalog

## Requirements

- **Android Studio** (recent enough for AGP 9). Its bundled JDK is all you need; you don't have to install Java separately.
- **Android SDK platform 37.** Install it from Android Studio's SDK Manager.
- To run the app, an **emulator** (Device Manager) or a **phone with USB debugging enabled** (Settings > About phone > tap "Build number" 7 times > Developer options > USB debugging).

## Run it

### Android Studio (recommended)
1. File > Open > choose the **`mobile/`** folder. Opening the repo root won't work.
2. Wait for Gradle sync to finish.
3. Pick a device in the toolbar and press **Run ▶** (Shift+F10).

### Command line
Run these from `mobile/`. Gradle needs a JDK and the SDK: point `JAVA_HOME` at Android Studio's bundled JDK and `ANDROID_HOME` at your SDK. The paths below are the ones on this machine.
```sh
export JAVA_HOME=/usr/local/android-studio/jbr
export ANDROID_HOME=$HOME/Android/Sdk

./gradlew assembleDebug          # build -> app/build/outputs/apk/debug/app-debug.apk
./gradlew installDebug           # build and install on the connected phone/emulator
./gradlew test                   # unit tests (JVM, no device needed)
./gradlew connectedAndroidTest   # instrumented tests (needs a device/emulator)
```

## Project layout

| Path | Purpose |
|---|---|
| `app/src/main/java/com/example/iot_project/` | Kotlin sources (`MainActivity.kt`, `ui/theme/`) |
| `app/src/main/res/` | Resources: strings, colors, themes, icons |
| `app/src/main/AndroidManifest.xml` | App manifest. Permissions go here, such as `INTERNET` or Bluetooth. |
| `app/src/test/` | Unit tests (JUnit 4) |
| `app/src/androidTest/` | Instrumented tests (run on a device) |
| `app/build.gradle.kts` | App module config and dependencies |
| `gradle/libs.versions.toml` | **All library and plugin versions.** Add new dependencies here first, then reference them in `app/build.gradle.kts`. |
| `gradle.properties` | Gradle speed-ups (build cache, configuration cache, parallel builds) |

## Rules for this project

- **Use only what the course taught**, so all the code can be explained at the exam: View Binding, RecyclerView, intents, Fragments + Navigation, ViewModel + LiveData, coroutines (`viewModelScope`), Retrofit + Moshi, Coil, and JUnit 4. Ask the team before adding anything else, such as Room, Flow, Hilt or Ktor.
- **Open decision:** the course builds UIs with **XML layouts**, but this app started from the **Compose** template. Agree on which one to use before building screens.
- The course's practicals use old Groovy `build.gradle` files. Translate their `implementation "..."` lines into `libs.versions.toml` + `build.gradle.kts` instead of pasting them.

## Troubleshooting

- **"SDK location not found" or a permission error on the SDK:** export `ANDROID_HOME` as shown above (this is enough on its own), or fix `local.properties`. It must point to an SDK your user can read, for example `sdk.dir=/home/<you>/Android/Sdk`. Running Android Studio as root rewrites it to `/root/Android/Sdk` and leaves root-owned files behind, so don't run it as root.
- **`JAVA_HOME is not set` on the command line:** export it as shown above.
- **The build acts strangely after you change dependencies:** run File > Sync Project with Gradle Files, or `./gradlew clean`.
