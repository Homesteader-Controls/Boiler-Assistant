# Boiler-Assistant
A modular, installer‑friendly controller for outdoor wood boilers, engineered for reliability, clarity, and real‑world performance

## Homesteader Controls development fork

This is the Homesteader Controls development line of Karl's
[Boiler Assistant](https://github.com/prairiewillow-rgb/Boiler-Assistant). It is beta firmware with its
own update service: controllers running it update only from this repository, and controllers running
Karl's firmware are unaffected.

- **Versions:** `YY.M.B` (year, month, build) plus a firewood series name, starting at **26.12.1 ASH**.
- **Hardware:** Arduino UNO R4 WiFi. The UNO R4 build has almost no flash to spare (CI reports the
  free bytes on every build), so new features are planned for larger boards.
- **Other builds:** the PID + VFD build lives on the
  [`vfd-version-1`](https://github.com/Homesteader-Controls/Boiler-Assistant/tree/vfd-version-1) branch.

### Install or update a controller

- **Over Wi-Fi:** from the controller's firmware update menu.
- **Over USB (Windows):** download `BoilerAssistant-Updater-<version>.zip` from
  [Releases](https://github.com/Homesteader-Controls/Boiler-Assistant/releases), unzip it, and run
  `Update-BoilerAssistant.cmd`. See its `README.txt`.

### Develop

| Task | Command |
|---|---|
| Run the host tests (burn engine, fan control, front panel) | `python tools/run_tests.py` |
| Rebuild the dashboard after editing a page or the version | `python tools/make_dashboard_gz.py` (needs Node.js) |
| Check the dashboard is current | `python tools/make_dashboard_gz.py --check` |
| Build the firmware | `arduino-cli compile --fqbn arduino:renesas_uno:unor4wifi --build-property "build.defines=-DF_CPU=48000000 -DNO_USB -DARDUINO_UNOR4_WIFI" --build-property "compiler.cpp.extra_flags=-fno-threadsafe-statics" BoilerAssistant_3_3_Total_Domination` |

The tests compile with g++/clang++, or Visual C++ from a Visual Studio install. The pinned board package
and library versions are listed in `.github/workflows/build.yml`.

The `build.defines` setting is the UNO R4 WiFi's own, minus `-DBACKTRACE_SUPPORT`. That setting adds the
core's crash printer, which the firmware replaces with its own crash record anyway; leaving it out
frees the flash the accessory support needs. `-fno-threadsafe-statics` saves a little more: the
firmware runs a single thread. Without these (or from the Arduino IDE, which cannot change them) the
firmware still builds and runs, with the LCD and keypad only.

### Accessories

Release firmware finds these on its own, including when plugged in while running. Any mix works.

| Accessory | Connects to | What it does |
|---|---|---|
| 20x4 I2C LCD | I2C (SDA/SCL) | The main display, as before. |
| I2C keypad | I2C (SDA/SCL) | Menus and settings, as before. |
| Built-in LED matrix | (on the board) | With no LCD, scrolls the readings and screens. With an LCD, it lights only to flash a warning during an alarm. If a shield covers it, press **0** on the home screen to stop using it (press again to undo; saved). |
| Modulino LED Matrix (up to 4) | Qwiic | Mount them in a row to the right of the board's matrix: together they scroll text as one wide display (with no LCD, the board's matrix joins in). A single matrix works as it comes (address 0x39). For more, give them addresses 0x40, 0x41 and 0x42 with Arduino's AddressChanger example (Arduino_Modulino library); they go left to right in that order. During an alarm the leftmost matrix flashes a warning (the board's red one, unless hidden) and the text moves along. |
| Modulino Knob | Qwiic | Replaces or joins the keypad. Turn to choose a key (the display shows what it does), press to send it, hold to go back or reset an alarm. |
| Modulino Buzzer | Qwiic | Beeps three times every 30 seconds while an alarm waits to be reset. |

### Release

Every push runs CI (tests, dashboard check, firmware build, OTA file) and publishes nothing. To
release, bump `FW_VERSION` in `Version.h`, run `python tools/make_dashboard_gz.py`, update the notes
in `WhatsNewDashboard.h`, push to `main`, then run the **Release** workflow from the Actions tab:

- **Without "publish":** builds the firmware, OTA file and USB updater as downloadable run artifacts,
  for testing.
- **With "publish":** also puts the release on the update service (`firmware-releases/` and `fw.ota`)
  and creates a GitHub release. Controllers are only offered a version newer than the one they run,
  and the workflow refuses to publish one that is not newer than the current release.
