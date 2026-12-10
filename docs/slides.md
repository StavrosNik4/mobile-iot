# Course notes: Mobile IoT Programming (mobile side)

These notes summarize what the course slides teach about the Android app. Use them as a **scope fence**: build the project with these tools and patterns and nothing more advanced, so every part of the app can be explained with course material at the exam.

Source: `slides/` (git-ignored PDFs). Firmware topics are left out for now.

## Exam (from lecture 1)

- Individual project: an **Android app and an embedded firmware that interact properly**.
- At the exam you explain how you built both. Expect theory questions on any course topic.
- The grade is based on code quality, the presentation, and your answers.
- The course book is *Programming Android with Kotlin* (O'Reilly). The practicals follow Google's old "Android Basics in Kotlin" codelabs, which use **Views, not Compose**.

## Where each topic is taught

| File | Topic |
|---|---|
| Lecture 1 | IoT intro, exam rules |
| Lecture 2 | Kotlin basics |
| Lecture 3 | Android Studio: templates, Views/ViewGroups, unit tests, RecyclerView, intents |
| Lecture 4 | Communication protocols: HTTP/REST, Bluetooth Low Energy (theory only) |
| Lecture 5 | Embedded devices (firmware, out of scope here) |
| Practical 01 | First app: layout editor, ConstraintLayout, TextView, ImageView, drawables |
| Practical 02 | Dice Roller: Kotlin class, `Button`, `setOnClickListener`, `Toast`, `findViewById` |
| Practical 03 | JUnit unit tests |
| Practical 04 | Lemonade app: TextView + ImageView, handling state transitions yourself |
| Practical 05 | Classes, inheritance, abstract/open classes |
| Practical 06 | Tip Time part 1: XML layout |
| Practical 07 | Tip Time part 2: View Binding, input handling |
| Practical 08 | Lists (`List`, `MutableList`, loops) |
| Practical 09 | RecyclerView part 1: data class, data source, adapter |
| Practical 10 | RecyclerView part 2: images, MaterialCardView, theme colors |
| Practical 11 | Collections (sets, maps), lambdas, higher-order functions |
| Practical 12 | Words app: explicit and implicit intents, companion objects |
| Practical 13 | Fragments, Navigation component, Safe Args |
| Practical 14 | Threads and coroutines (Kotlin Playground) |
| Practical 15 | Mars Photos: Retrofit, Moshi, ViewModel + LiveData, INTERNET permission |
| Practical 16 | Mars Photos: Coil image loading, data binding adapters |

## Allowed toolset

### Kotlin language (lecture 2, practicals 02, 05, 08, 11, 12, 14)
- `val`/`var`, type inference, top-level declarations, `fun` with return types / `Unit`.
- Types: `Byte/Short/Int/Long`, unsigned types, `Float/Double`, `Char`, `Boolean`, `String` (templates `"${x}"`, raw `"""` strings), `arrayOf`, conversions (`toInt()`, `toDouble()`, `toDoubleOrNull()`).
- Control flow: `if`/`else` as an expression, `when`, `while`, `for` over ranges (`1..6`, `'a'..'x'`) and collections, `break`/`continue`, `in`, `repeat`.
- Classes: primary constructors, properties, `abstract`/`open` classes, `override`, `data class`, `object` singletons, `companion object` with `const val`, `vararg`, `toString()` override, the `with(obj) {}` and `let {}` scope functions, `lateinit`, `by lazy`, `private` members, nullable types with `?.`, `!!`, and the backing-property pattern (`_x` private, `x` public).
- Collections: `listOf`, `mutableListOf`, `setOf`, `mutableSetOf`, `mutableMapOf`, `"a" to 1`, `[]`, `first()`, `last()`, `contains()`, `add/addAll/remove/removeAt/clear`, `isEmpty()`, `sorted()`, `sortedWith {}`, `filter {}`, `map {}`, `forEach {}`, `joinToString()`, `shuffled()`, `take(n)`, `toSet()`.
- Lambdas, `it`, function types `(Int) -> Int`, higher-order functions.
- `kotlin.math` (`PI`, `sqrt`, `ceil`), `Math.random()`, `(1..n).random()`.

### Project and UI (lecture 3, practicals 01, 02, 04, 06, 07, 10)
- Android Studio project templates; the course uses **Empty Activity** (Views-based, with `AppCompatActivity`).
- UI is built with **XML layouts**: `ConstraintLayout` (constraints, `0dp` = match constraint), `FrameLayout`, `LinearLayout`.
- Views: `TextView`, `ImageView` (`scaleType="centerCrop"`, `srcCompat`, `setImageResource`), `Button`, `EditText` (`inputType="numberDecimal"`, `hint`), `RadioGroup`/`RadioButton` (`checkedButton`, `checkedRadioButtonId`), `Switch` (`isChecked`), `MaterialCardView`.
- Resources: `strings.xml` (no hardcoded strings, `getString(R.string.x, arg)` with `%s`), `colors.xml`, `themes.xml` (+ night theme), drawables via Resource Manager, `tools:text` placeholders, `@StringRes`/`@DrawableRes` annotations.
- Accessing views: `findViewById` first, then **View Binding** (`buildFeatures { viewBinding = true }`, `ActivityMainBinding.inflate(layoutInflater)`, `setContentView(binding.root)`).
- Events and feedback: `setOnClickListener {}`, `Toast.makeText(...).show()`.
- Formatting: `NumberFormat.getCurrencyInstance()`.
- Options menu in the app bar: `onCreateOptionsMenu`, `onOptionsItemSelected`, `menu.findItem`, `ContextCompat.getDrawable` (practical 13).

### Lists (lecture 3, practicals 09, 10, 13)
- `RecyclerView` with `LinearLayoutManager` or `GridLayoutManager`, a custom `RecyclerView.Adapter` with a `ViewHolder` (`getItemCount`, `onCreateViewHolder`, `onBindViewHolder`), `list_item.xml`, `setHasFixedSize(true)`, `DividerItemDecoration`.
- Code layout: a `model` package (data classes), a `data` package (`Datasource` class), an `adapter` package.

### Screens and navigation (lecture 3, practicals 12, 13)
- **Intents**: explicit (`Intent(context, DetailActivity::class.java)`, `putExtra`, `intent?.extras?.getString`) and implicit (`Intent(Intent.ACTION_VIEW, Uri.parse(url))`).
- **Fragments**: `onCreateView` inflates the binding, `onViewCreated` sets up views, and `onDestroyView` sets `_binding = null`. Uses `requireContext()` and `arguments?.let {}`.
- **Navigation component**: single activity with a `FragmentContainerView` as `NavHostFragment`, `nav_graph.xml` (destinations, actions, arguments, start destination, labels), **Safe Args** (`XxxFragmentDirections.actionAToB(arg)`, `findNavController().navigate(action)`), `setupActionBarWithNavController`, `onSupportNavigateUp`.

### Concurrency (practicals 14, 15)
- `Thread {}` / `Thread.sleep` (as an illustration of race conditions).
- Coroutines: `suspend fun`, `delay`, `runBlocking`, `launch`, `async`/`await`, and in the app **`viewModelScope.launch`**. (`GlobalScope` appears only in the playground.)

### Architecture and state (practicals 15, 16)
- **ViewModel** + **LiveData** (`MutableLiveData` private, `LiveData` public), driven from the fragment.
- **Data Binding** (`<layout>`/`<data>`/`<variable>` in XML, `@{viewModel.x}`, `lifecycleOwner`), and a `@BindingAdapter` for custom attributes.

### Networking (lecture 4, practicals 15, 16)
- Theory: client-server, HTTP requests and responses, URL parts, methods (GET/POST/PUT/DELETE), status codes (2xx/4xx/5xx), REST principles.
- Practice: **Retrofit** (`Retrofit.Builder().baseUrl().addConverterFactory().build()`, an interface with `@GET("path") suspend fun ...`, an `object` holding `retrofit.create(...)` `by lazy`).
- Converters: `ScalarsConverterFactory` (raw `String`), then **Moshi** (`Moshi.Builder().add(KotlinJsonAdapterFactory())`, `MoshiConverterFactory`, `@Json(name = "...")` on data class fields).
- Error handling: `try { ... } catch (e: Exception) { status = "Failure: ${e.message}" }`, and checking Logcat when the app crashes.
- `<uses-permission android:name="android.permission.INTERNET" />` in the manifest.
- Images from URLs: **Coil** (`imgView.load(uri) { placeholder(...); error(...) }`, `toUri().buildUpon().scheme("https")`).

### Bluetooth Low Energy (lecture 4, theory only)
- Covered: BLE versus Classic Bluetooth, advertising on channels 37/38/39 (advertising interval, scan window, scan interval), the stack (PHY, LL, HCI, L2CAP, ATT, SMP, GATT, GAP), connection setup (scanner/advertiser, then central/peripheral, i.e. GATT client/server), and GATT terms: **service, characteristic, descriptor, UUIDs** (SIG base `xxxxxxxx-0000-1000-8000-00805F9B34FB`), discovery commands, **notifications versus indications**.
- **Not covered**: any Android BLE code (`BluetoothManager`, `BluetoothLeScanner`, `BluetoothGatt`, runtime Bluetooth permissions). If the project's phone↔board link uses BLE, that Android code goes beyond the slides. Keep it minimal and be ready to explain it with the GATT concepts above.

### Testing (lecture 3, practical 03)
- JUnit 4 unit tests in `src/test` (`@Test`, `assertEquals`, `assertTrue(msg, cond)`, `assertFalse`, `assertNull`, `assertNotNull`, `assertSame`, `assertNotEquals`).
- Instrumented tests (`androidTestImplementation`) are mentioned but not practiced.

## Not covered in class (avoid, or justify if needed)

- **Jetpack Compose** (the course is entirely XML + Views).
- `StateFlow`/`Flow`, Room, DataStore/SharedPreferences, WorkManager, services, dependency injection (Hilt/Koin), Ktor, kotlinx.serialization, OkHttp interceptors.
- Runtime permissions, notifications, background location, and Android sensor APIs.
- Espresso and Compose UI tests.

## Mismatch with the current `mobile/` project (undecided)

The `mobile/` app was created from the **Empty Compose Activity** template: Compose + Material 3 with `ComponentActivity`, and no XML layouts, View Binding, AppCompat, Fragments or Navigation. The course teaches the Views stack instead. Options:
1. Switch to XML Views + View Binding (closest to the course; needs `appcompat`, `material`, `constraintlayout` dependencies and an `AppCompatActivity`).
2. Keep Compose for the UI only, and use the course's patterns everywhere else (ViewModel/LiveData, coroutines, Retrofit/Moshi).

Not decided yet.

Version and tooling differences to keep in mind when following the practicals:
- The practicals use the old Groovy `build.gradle` with `buildscript { ext { ... } }`, `kotlin-android` and `kotlin-kapt`. This project uses Gradle Kotlin DSL, a version catalog (`gradle/libs.versions.toml`) and AGP 9 with built-in Kotlin, so there is no `kotlin-android` plugin. Translate the dependency lines; don't copy them verbatim.
- Library versions in the practicals: Navigation 2.5.2, Retrofit 2.9.0, Moshi 1.13.0, Coil 1.1.1. Newer versions of the same libraries are fine. Coil 2+ keeps the same `imageView.load(url) {}` API (Coil 3 moved the package to `coil3`).
- Some practical APIs are deprecated now: `setHasOptionsMenu`/`onCreateOptionsMenu` in fragments (replaced by `MenuProvider`) and `GlobalScope`. Data Binding and Safe Args need annotation-processing or Gradle-plugin setup, which must be checked against AGP 9 before relying on them.
- minSdk: the course uses 21. This project uses 24, which is fine.
