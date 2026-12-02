Boiler Assistant Controller Update and Setup Guide
Homesteader Controls - https://github.com/Homesteader-Controls/Boiler-Assistant

BEFORE YOU START

- Unzip the whole updater folder first. Running it from inside the zip fails.
- Use a USB data cable (a charge-only cable will not work).
- Close Arduino IDE and any Serial Monitor before running the updater.
- Disconnect the 120-volt power adapter from the controller.
- Do not disconnect USB power or the controller during an upload.

INSTALL A FIRMWARE UPDATE

1. Connect the controller to the computer with the USB data cable.
2. Double-click Update-BoilerAssistant.cmd.
3. Press Enter when prompted.
4. The updater downloads the current Homesteader Controls release, checks
   it, and detects the board automatically.
5. If detection fails, enter the UNO R4 WiFi COM port when asked.
6. Wait for "Update completed successfully." before disconnecting the board.

Without an internet connection the updater installs the firmware bundled in
its firmware folder instead. Arduino IDE is not required. The controller
restarts automatically after a successful update.

To find the COM port in Windows if needed:

1. Right-click the Windows Start button and open Device Manager.
2. Expand Ports (COM & LPT).
3. Disconnect the UNO R4 WiFi USB cable and note which port disappears.
4. Connect the USB cable again and note which port returns.
5. Enter that COM number in the updater, for example COM3.

If Ports (COM & LPT) does not appear, check the USB cable and try another
USB port.

INITIAL WI-FI SETUP

1. Power on the Boiler Assistant controller.
2. On a phone or computer, connect to the BoilerAssistant-Setup network.
3. Open a browser and go to http://192.168.4.1.
4. Enter a display name for the controller.
5. Enter the home Wi-Fi name and password exactly as shown by the router.
   The network must support 2.4 GHz or mixed 2.4/5 GHz operation.
6. Create a Control/API Password and keep it somewhere safe.
7. Save the form and wait for the controller to restart.

The Control/API Password is required when changing protected dashboard
settings or resetting alarms.

OPEN THE DASHBOARD

1. Connect the phone or computer to the same home Wi-Fi network as the
   controller.
2. On the controller, open the menu and select D - Network - Status.
3. Note the displayed IP address, for example 192.168.1.42.
4. Open a browser and go to that address, for example http://192.168.1.42/
5. The hostname may also work: http://boilerassistant/
6. Select Set control token and enter the Control/API Password before saving
   protected settings or resetting alarms.

IF THE UPDATE FAILS

The updater retries once by itself. If the upload still fails, it asks you
to put the board into upload mode by hand:

1. Unplug the USB cable, wait 5 seconds, and plug it back in.
2. Press the UNO R4 WiFi RESET button twice quickly. The orange L LED next
   to the USB connector slowly fades in and out.
3. Press Enter in the updater window to try again.

A failed or interrupted upload leaves the controller blank (the LCD shows
nothing) until an upload succeeds. The board is not damaged: its bootloader
is protected, and the next successful upload restores it.

Also check:

- Arduino IDE and any Serial Monitor are closed.
- The cable is a USB data cable; try another USB port.
- If asked, check Windows Device Manager for the correct COM port.
- Do not unplug the controller while an upload is in progress.

FOR SUPPORT

Update-BoilerAssistant.cmd -DryRun      checks everything except the upload
Update-BoilerAssistant.cmd -Port COM5   skips board detection
