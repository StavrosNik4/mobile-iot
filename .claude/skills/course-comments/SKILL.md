---
name: course-comments
description: Add exam-preparation comments to our Kotlin or C++ code that link each concept to where the course taught it (lecture page or practical class), so the team can study from the code before the presentation. Only run when the user asks for it explicitly.
disable-model-invocation: true
argument-hint: "[files or folders, e.g. firmware/motion/src or mobile/app/src/main]"
---

# Course comments

At the presentation, the professor asks questions about the course's **theory** (lectures) and **practical classes**. This skill adds comments to our code that explain each concept **in course terms** and say **where it was taught**, so the code doubles as study material.

**Only run when the user asks** (`/course-comments …`). The user decides when the comments go into the code and when they get committed.

## 1. Choose the files

- Use the files or folders in the arguments: `$ARGUMENTS`. If there are none, **ask** which files or project.
- **Only our own code:**
  - `firmware/*/src/**` (`.cpp`, `.h`)
  - `mobile/app/src/**` (`.kt`)
  - our copies of starter code inside `mobile/`
- **Never touch:**
  - third-party or course sample code: `ble-starter-android/`, `BLE_GattServer_CharacteristicUpdates/`
  - the Mbed/Android framework packages
  - generated or build folders

## 2. Find the course references

- **Start with the verified table in [`references.md`](references.md)** (same folder). Every entry was checked in the PDFs.
- **A concept that's not in the table?** Look it up before citing it.
  - The PDFs are in `slides/` (no password; read them with pymupdf from the repo's `.venv`: `.venv/bin/python -I`, `pymupdf.open(path)[p-1].get_text()`).
  - `docs/slides.md` → "Where each topic is taught" maps topics to lectures and practicals.
  - Add the new, checked entry to `references.md`.
- **Never invent a page number.** If you can't confirm the page, cite only the lecture or practical (`[L5]`, `[P13]`).

## 3. Write the comments

- **At the top of each file**, a short "Course topics in this file:" list with tags, for example:
  ```cpp
  /*
   * Course topics in this file:
   *   [L1 p.8-11] the 4 parts of an IoT system: this board is the SENSOR + DATA PROCESSING part
   *   [L5 p.8]    microcontroller peripherals: I/O pins, UART, I2C, timers
   */
  ```
- **At the line where a concept is used**, a short "what and why" with a tag:
  - `[L4 p.16]` = lecture 4, page 16
  - `[P09]` = practical class 9
  ```kotlin
  // [L4 p.16] notification: the server pushes the value; the client doesn't poll
  // [P15] ViewModel + LiveData, as in Mars Photos
  // [P07] View Binding instead of findViewById
  ```
- **Skip what the course doesn't teach** (runtime Bluetooth permissions, the GATT operation queue, Euler-rate equations, I2C register details, …). Add **no** course comment and **no** `[not in course]` tag (the user's choice). Leave the existing ordinary comments alone.
- **Explain concepts, not obvious syntax.** Do explain course-taught Kotlin features the first time they appear in a file (`lateinit`, `by lazy`, `?.let`, data classes, lambdas, companion objects; see `references.md`).
- **Add to the existing comments,** prefixing them with a tag where they already explain a course concept; don't duplicate or reword them. Keep each new comment to 1–3 lines.
- **For C++ firmware,** expect mostly lecture 1 and 5 references (the practicals are Android). Practical links only where the concept really matches (a C++ class/struct ↔ Kotlin class/data class [P05]/[P09], shared data between flows of execution [P14]).

## 4. Check, then hand over

1. **Comments only:** compare against git (`git diff`) and make sure no code line changed.
2. **Build:**
   - firmware: `cd firmware && ~/.platformio/penv/bin/pio run -d <project>`, or `PROGRAM=<name> pio run` for the OS 5 programs in `src/`. Grep the log for `src/`: no new warnings.
   - app: `cd mobile && JAVA_HOME=/usr/local/android-studio/jbr ANDROID_HOME=$HOME/Android/Sdk ./gradlew assembleDebug`
3. **Show the user** a few example comments, the list of references used, and `git diff --stat`.
4. **Don't commit or push.** Tell the user how to undo everything: `git checkout -- <files>`.
