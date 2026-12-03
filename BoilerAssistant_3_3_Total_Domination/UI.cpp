/*
 * Boiler Assistant - UI
 * Author: The Architect Collective
 * Maintainer: Karl (Embedded Systems Architect)
 * License: CC BY-NC-SA 4.0
 */

#include "UI.h"
#include "DebugLog.h"
#include "SystemState.h"
#include "SystemData.h"
#include "EEPROMStorage.h"
#include "EnvironmentalLogic.h"
#include "WiFiProvisioning.h"
#include "RuntimeCredentials.h"
#include "OTAUpdater.h"
#include "Version.h"
#include "I2CBus.h"
#include "FanDimmer.h"
#include "Panel.h"
#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_PCF8574.h>
#include <Arduino.h>
#include <WiFiS3.h>
#include <EEPROM.h>

/* ============================================================
 *  COMPATIBILITY SHIMS (v2.2 -> v3.3.6)
 * ============================================================ */
#ifndef MAX_WATER_PROBES
#define MAX_WATER_PROBES 8
#endif

#ifndef PROBE_ROLE_COUNT
#define PROBE_ROLE_COUNT 8
#endif

/* ============================================================
 *  EXTERNALS
 * ============================================================ */

extern void eeprom_saveProbeRoles();
extern bool sensors_setTankProbe(uint8_t index);
extern RuntimeCredentials runtimeCreds;

// combustion EEPROM hooks
extern void eeprom_saveSetpoint(int v);
extern void eeprom_saveClampMin(int v);
extern void eeprom_saveClampMax(int v);
extern void eeprom_saveDeadzone(uint8_t mode);
extern void eeprom_saveFlueLow(int v);
extern void eeprom_saveFlueRecovery(int v);
extern void eeprom_saveBoostTime(int v);
extern void eeprom_saveDeadband(int v);

// environmental EEPROM hooks
extern void eeprom_saveEnvSeasonStarts();
extern void eeprom_saveEnvSeasonHyst();
extern void eeprom_saveEnvSeasonSetpoints();
extern void eeprom_saveEnvSeasonTankValues();
extern void eeprom_saveEnvSeasonClampValues();
extern void eeprom_saveEnvSeasonMode(uint8_t mode);
extern void eeprom_saveEnvAutoSeason(bool en);
extern void eeprom_saveEnvLockoutHours(uint8_t hours);
extern void eeprom_saveEmberGuardianMinutes(int v);

// run mode / tank setpoint EEPROM hooks
extern void eeprom_saveRunMode(uint8_t mode);
extern void eeprom_saveTankLow(int16_t v);
extern void eeprom_saveTankHigh(int16_t v);

// Unified redraw flag
#define uiNeedRedraw sys.uiNeedsRefresh

extern UIState uiState;

// BurnEngine hook
extern void burnengine_startBoost();
extern void burnengine_resetSensorFault();
extern bool burnengine_guardianPaused();

/* ============================================================
 *  EDIT BUFFERS
 * ============================================================ */
extern String newSetpointValue;
extern String boostTimeEditValue;
extern String deadbandEditValue;
extern String clampMinEditValue;
extern String clampMaxEditValue;
extern String emberGuardianEditValue;
extern String flueLowEditValue;
extern String flueRecEditValue;

static String tankLowEditValue;
static String tankHighEditValue;

/* ============================================================
 *  PROBE ROLE NAMES
 * ============================================================ */
static const char* roleNames[] = {
    "MAIN TANK",
    "L1 SUPPLY",
    "L1 RETURN",
    "L2 SUPPLY",
    "L2 RETURN",
    "TANK BOTTOM",
    "TANK TOP",
    "EXTRA"
};

/* ============================================================
 *  PROBE ROLE UI STATE
 * ============================================================ */
static uint8_t selectedRole = 0;
static uint8_t selectedPhys = 0;

/* ============================================================
 *  LCD RENDERER
 * ============================================================ */
static LiquidCrystal_PCF8574* lcdRef = nullptr;
static char lcdLast[4][21] = {};
static bool lcdLineValid[4] = {};
static bool lcdOnline = false;
static bool lcdAttempted = false;
static unsigned long lcdLastAttemptMs = 0;
static unsigned long lcdLastHealthMs = 0;
static uint32_t lcdBusGeneration = 0;
static const uint8_t LCD_I2C_ADDRESS = 0x27;
static const unsigned long LCD_SLEEP_MS = 5UL * 60UL * 1000UL;
static unsigned long lcdLastActivityMs = 0;
static bool lcdBacklightOn = true;

static bool lcdAlertActive() {
    return sys.safetyState != SAFETY_OK || sys.emberGuardianLatched ||
           sys.exhaustFallbackActive;
}

static void lcdInvalidate() {
    for (uint8_t i = 0; i < 4; ++i) lcdLineValid[i] = false;
}

static void lcdFailed() {
    DBG_PRINTLN("LCD: no ACK; reinit");
    lcdOnline = false;
    lcdLastAttemptMs = millis();
    lcdInvalidate();
    i2cbus_requestRecovery();
}

static bool lcdConnected() {
    Wire.beginTransmission(LCD_I2C_ADDRESS);
    return Wire.endTransmission() == 0;
}

static bool lcdEnsureReady() {
    if (!lcdRef || !i2cbus_ready()) return false;
    unsigned long now = millis();
    if (!lcdOnline && lcdAttempted && now - lcdLastAttemptMs < 5000UL) return false;

    if (!lcdOnline || lcdBusGeneration != i2cbus_generation()) {
        lcdAttempted = true;
        lcdLastAttemptMs = now;
        lcdInvalidate();
        if (!lcdConnected()) {
            lcdFailed();
            return false;
        }
        lcdRef->begin(20, 4);
        // begin() calls Wire.begin(); restore the shared-bus configuration.
        Wire.setClock(100000);
        Wire.setWireTimeout(25000, false);
        lcdBacklightOn = lcdAlertActive() || now - lcdLastActivityMs < LCD_SLEEP_MS;
        lcdRef->setBacklight(lcdBacklightOn ? 255 : 0);
        if (!lcdConnected()) {
            lcdFailed();
            return false;
        }
        lcdOnline = true;
        lcdBusGeneration = i2cbus_generation();
        lcdLastHealthMs = millis();
        DBG_PRINTLN("LCD: init");
    }

    if (now - lcdLastHealthMs >= 1000UL) {
        lcdLastHealthMs = now;
        // ACK checks the backpack, not LCD cursor state or individual writes.
        if (!lcdConnected()) {
            lcdFailed();
            return false;
        }
    }
    if (lcdAlertActive()) lcdLastActivityMs = now;
    bool backlight = now - lcdLastActivityMs < LCD_SLEEP_MS;
    if (backlight != lcdBacklightOn) {
        lcdRef->setBacklight(backlight ? 255 : 0);
        if (!lcdConnected()) {
            lcdFailed();
            return false;
        }
        lcdBacklightOn = backlight;
    }
    return true;
}

bool ui_alertActive() { return lcdAlertActive(); }
bool ui_lcdOnline() { return lcdOnline; }
void ui_wake() { lcdLastActivityMs = millis(); }

static void lcd4(const char* l1, const char* l2, const char* l3, const char* l4) {
    panel_show(l1, l2, l3, l4);  // LED matrices, if connected
    if (!lcdEnsureReady()) return;
    const char* lines[4] = { l1, l2, l3, l4 };
    char marker = panel_lcdMarker();  // key selected with the knob
    for (int i = 0; i < 4; i++) {
        char padded[21];
        memset(padded, ' ', 20);
        padded[20] = '\0';
        size_t length = 0;
        while (length < 20 && lines[i][length] != '\0') ++length;
        memcpy(padded, lines[i], length);
        if (i == 3 && marker) {
            padded[17] = '[';
            padded[18] = marker;
            padded[19] = ']';
        }
        if (!lcdLineValid[i] || memcmp(padded, lcdLast[i], 20) != 0) {
            lcdRef->setCursor(0, i);
            lcdRef->print("                    ");
            lcdRef->setCursor(0, i);
            lcdRef->print(padded);
            if (!lcdConnected()) {
                lcdFailed();
                return;
            }
            memcpy(lcdLast[i], padded, sizeof(padded));
            lcdLineValid[i] = true;
        }
    }
}

/* ============================================================
 *  SAFETY LOCKOUT SCREEN
 * ============================================================ */
static void ui_showSafetyLockout(int tankF)
{
    char line2[21];
    snprintf(line2, 21, " TANK TEMP: %3dF", tankF);

    if (sys.safetyState == SAFETY_SENSOR_FAULT) {
        const char* faultLine = " SENSOR UNKNOWN     ";
        if (sys.sensorFaultMask == SENSOR_FAULT_EXHAUST) {
            faultLine = " EXHAUST SENSOR BAD ";
        } else if (sys.sensorFaultMask == SENSOR_FAULT_TANK) {
            faultLine = " TANK SENSOR BAD    ";
        } else if (sys.sensorFaultMask == (SENSOR_FAULT_EXHAUST | SENSOR_FAULT_TANK)) {
            faultLine = " BOTH SENSORS BAD   ";
        }

        lcd4(
            " SENSOR FAULT LOCK ",
            faultLine,
            " SYSTEM STOPPED    ",
            " PRESS * TO RESET  "
        );
        return;
    }

    lcd4(
        " HIGH TEMP LOCKOUT ",
        line2,
        " SYSTEM STOPPED    ",
        " PRESS * TO RESET  "
    );
}

static void ui_showExhaustFallback()
{
    lcd4(
        "EXHAUST PROBE FAULT ",
        "CLEAN OR REPLACE    ",
        "FAN AT MAX CLAMP    ",
        "PRESS * TO RESET    "
    );
}

/* ============================================================
 *  BOOT SCREEN
 * ============================================================ */
static void ui_centerName(char* line)
{
    const char* name = runtimeCreds.displayName;
    size_t length = 0;
    while (length < 20 && name[length] >= 32 && name[length] <= 126) {
        length++;
    }

    memset(line, ' ', 20);
    line[20] = '\0';
    size_t start = (20 - length) / 2;
    memcpy(line + start, name, length);
}

static void showBootScreen() {
    char nameLine[21];
    ui_centerName(nameLine);

    lcd4("  BOILER ASSISTANT  ", "", "", "");
    delay(300);
    lcd4("  BOILER ASSISTANT  ", "    INITIALIZING    ", "", "");
    delay(300);

    const char* bar[] = {
        "                    ","#                   ","##                  ",
        "###                 ","####                ","#####               ",
        "######              ","#######             ","########            ",
        "#########           ","##########          ","###########         ",
        "############        ","#############       ","##############      ",
        "###############     ","################    ","#################   ",
        "##################  ","################### ","********************"
    };

    for (int i = 0; i < 21; i++) {
        lcd4("  BOILER ASSISTANT  ", "    INITIALIZING    ", bar[i], "");
        delay(70);
    }

    lcd4("  BOILER ASSISTANT  ", "    INITIALIZING    ",
         bar[20], "  SYSTEM CHECK OK   ");
    delay(800);

    char versionLine[21];
    snprintf(versionLine, sizeof(versionLine), "    V%s %s", FW_VERSION, FW_CODENAME);
    lcd4("      WELCOME       ", nameLine, "  LOADING SYSTEMS   ", versionLine);
    delay(700);
}

/* ============================================================
 *  UI INIT
 * ============================================================ */
void ui_init() {
    static LiquidCrystal_PCF8574 lcd(LCD_I2C_ADDRESS);
    lcdRef = &lcd;
    lcdLastActivityMs = millis();

    if (lcdEnsureReady()) showBootScreen();

    uiState = UI_HOME;
    uiNeedRedraw = true;
}

/* ============================================================
 *  HOME SCREEN
 * ============================================================ */
static void ui_showHome(double exhaustF_unused, int fanPercent) {
    char l1[21], l2[21], l3[21], l4[21];

    if (sys.emberGuardianLatched) {
        lcd4(
            "   EMBER GUARDIAN   ",
            "   DAMPER/FAN OFF   ",
            "      PRESS *       ",
            "     TO RESET       "
        );
        return;
    }

    int tankIndex = (sys.probeRoleMap[PROBE_TANK] < sys.waterProbeCount)
                    ? sys.probeRoleMap[PROBE_TANK]
                    : 0;

    int tankF = (int)(sys.waterTempF[tankIndex] + 0.5);

    if (sys.safetyState != SAFETY_OK) {
        ui_showSafetyLockout(tankF);
        return;
    }

    if (sys.exhaustFallbackActive) {
        ui_showExhaustFallback();
        return;
    }

    snprintf(l1, 21, "E/SPT:%3dF  W/H:%03dF",
             sys.exhaustSetpoint, sys.tankHighSetpointF);

    double dispF = sys.exhaustSmoothF;

    if (isnan(dispF))
        snprintf(l2, 21, "E/CUR:---   W/L:%03dF", sys.tankLowSetpointF);
    else
        snprintf(l2, 21, "E/CUR:%3dF  W/L:%03dF",
                 (int)(dispF + 0.5), sys.tankLowSetpointF);

    if (sys.burnState == BURN_IDLE || fanPercent <= 0)
        snprintf(l3, 21, "FAN:  0%%    W/C:%03dF", tankF);
    else
        snprintf(l3, 21, "FAN:%3d%%    W/C:%03dF", fanPercent, tankF);

    switch (sys.burnState) {
        case BURN_IDLE:        snprintf(l4, 21, "IDLE          "); break;
        case BURN_RAMP:        snprintf(l4, 21, "RAMPING UP    "); break;
        case BURN_HOLD:        snprintf(l4, 21, "IN THE ZONE!! "); break;
        case BURN_BOOST:       snprintf(l4, 21, sys.damperDelayActive ? "DAMPER DELAY  " : "BOOSTING      "); break;
        case BURN_EMBER_GUARD: snprintf(l4, 21, "EMBER GUARD   "); break;
        default:               snprintf(l4, 21, "UNKNOWN       "); break;
    }

    if (!sys.emberGuardianActive &&
        sys.emberGuardianTimerActive &&
        sys.emberGuardianTimerMinutes > 0)
    {
        unsigned long now = millis();
        unsigned long elapsed = now - sys.emberGuardianStartMs;
        unsigned long total = (unsigned long)sys.emberGuardianTimerMinutes * 60000UL;

        long remainingMs = (long)total - (long)elapsed;
        if (remainingMs < 0) remainingMs = 0;

        // M:SS so the countdown visibly ticks instead of sitting
        // frozen on a whole-minute number.
        unsigned long remSec = (unsigned long)remainingMs / 1000UL;
        int remMin = (int)(remSec / 60UL);
        int remSecOnly = (int)(remSec % 60UL);

        snprintf(l4, 21, burnengine_guardianPaused() ? "EMBER PAUSE %2d:%02d" :
                 "EMBER GUARD %2d:%02d", remMin, remSecOnly);
    }

    lcd4(l1, l2, l3, l4);
}

/* ============================================================
 *  COMBUSTION MENU
 * ============================================================ */
static void ui_showCombustionMenu() {
    lcd4(
        "1: EXHAUST SETPOINT",
        "2: CLAMP/DBAND/BOOST",
        "3: DEADZONE FAN    ",
        "4: EMBER GUARDIAN  "
    );
}

static void ui_showClampDeadbandMenu() {
    char l1[21], l2[21], l3[21], l4[21];

    snprintf(l1, 21, "1: MIN CLAMP: %3d%%", sys.clampMinPercent);
    snprintf(l2, 21, "2: MAX CLAMP: %3d%%", sys.clampMaxPercent);
    snprintf(l3, 21, "3: DEADBAND:  %3dF",  sys.deadbandF);
    snprintf(l4, 21, "4: BOOST TIME     ");

    lcd4(l1, l2, l3, l4);
}

static void ui_showClampMin() {
    char l2[21], l3[21];
    snprintf(l2, 21, "CURRENT: %3d%%", sys.clampMinPercent);
    snprintf(l3, 21, "NEW: %s", clampMinEditValue.c_str());

    lcd4(
        "SET MIN CLAMP     ",
        l2, l3,
        "*=BACK   #=SAVE    "
    );
}

static void ui_showBoostTime() {
    char l2[21], l3[21];
    snprintf(l2, 21, "CURRENT: %3d SEC", sys.boostTimeSeconds);
    snprintf(l3, 21, "NEW: %s", boostTimeEditValue.c_str());

    lcd4(
        "SET BOOST TIME    ",
        l2,
        l3,
        "*=BACK   #=SAVE    "
    );
}

static void ui_showClampMax() {
    char l2[21], l3[21];
    snprintf(l2, 21, "CURRENT: %3d%%", sys.clampMaxPercent);
    snprintf(l3, 21, "NEW: %s", clampMaxEditValue.c_str());

    lcd4(
        "SET MAX CLAMP     ",
        l2, l3,
        "*=BACK   #=SAVE    "
    );
}

static void ui_showDeadband() {
    char l2[21], l3[21];
    snprintf(l2, 21, "CURRENT: %3dF", sys.deadbandF);
    snprintf(l3, 21, "NEW: %s", deadbandEditValue.c_str());

    lcd4(
        "SET DEADBAND      ",
        l2, l3,
        "*=BACK   #=SAVE    "
    );
}

static void ui_showDeadzoneFanMenu() {
    bool modeAlwaysOn   = (sys.deadzoneFanMode == 1);
    bool modeAllowedOff = (sys.deadzoneFanMode == 0);

    char line2[21];
    char line3[21];

    snprintf(line2, sizeof(line2),
             "1:FAN ALWAYS ON %s",
             modeAlwaysOn ? "  <-" : " ");

    snprintf(line3, sizeof(line3),
             "2:FAN ALLOWED OFF %s",
             modeAllowedOff ? "<-" : " ");

    lcd4(
        "DEADZONE FAN RULES",
        line2,
        line3,
        "*=BACK             "
    );
}

/* ============================================================
 *  EXHAUST SETPOINT EDIT
 * ============================================================ */
static void ui_showSetpoint() {
    char l2[21], l3[21];
    snprintf(l2, 21, "CURRENT: %3dF", sys.exhaustSetpoint);
    snprintf(l3, 21, "NEW: %s", newSetpointValue.c_str());

    lcd4(
        "EXHAUST SETPOINT  ",
        l2, l3,
        "*=BACK   #=SAVE    "
    );
}

/* ============================================================
 *  EMBER GUARDIAN MENU
 * ============================================================ */
static void ui_showEmberGuardianMenu() {
    lcd4(
        "EMBER GUARDIAN    ",
        "1: TIMER           ",
        "2: FLUE LOW THRESH ",
        "3: FLUE REC THRESH "
    );
}

static void ui_showEmberGuardianTimer() {
    char l2[21], l3[21];
    snprintf(l2, 21, "CURRENT: %2d MIN", sys.emberGuardianTimerMinutes);
    snprintf(l3, 21, "NEW: %s", emberGuardianEditValue.c_str());

    lcd4(
        "EMBER TIMER       ",
        l2, l3,
        "*=BACK   #=SAVE    "
    );
}

/* ============================================================
 *  FLUE THRESHOLDS
 * ============================================================ */
static void ui_showFlueLow() {
    char l2[21], l3[21];
    snprintf(l2, 21, "CURRENT: %3dF", sys.flueLowThreshold);
    snprintf(l3, 21, "NEW: %s", flueLowEditValue.c_str());

    lcd4(
        "FLUE LOW THRESH   ",
        l2, l3,
        "*=BACK   #=SAVE    "
    );
}

static void ui_showFlueRec() {
    char l2[21], l3[21];
    snprintf(l2, 21, "CURRENT: %3dF", sys.flueRecoveryThreshold);
    snprintf(l3, 21, "NEW: %s", flueRecEditValue.c_str());

    lcd4(
        "FLUE RECOVERY THR ",
        l2, l3,
        "*=BACK   #=SAVE    "
    );
}

/* ============================================================
 *  BOILER CONTROL MENU
 * ============================================================ */
static void ui_showBoilerMenu() {
    lcd4(
        "1: RUN MODE        ",
        "2: LOW WATER SET   ",
        "3: HIGH WATER SET  ",
        "4: SAFETY STATUS   "
    );
}

static void ui_showRunMode() {
    char l2[21], l3[21];

    snprintf(l2, 21, "1: CONTINUOUS%s",
             (sys.controlMode == RUNMODE_CONTINUOUS ? " <-" : ""));

    snprintf(l3, 21, "2: AUTO TANK%s",
             (sys.controlMode == RUNMODE_AUTO_TANK ? "  <-" : ""));

    lcd4(
        "SELECT RUN MODE   ",
        l2, l3,
        "*=BACK             "
    );
}

static void ui_showTankLow() {
    char l2[21], l3[21];
    snprintf(l2, 21, "CURRENT: %3dF", sys.tankLowSetpointF);
    snprintf(l3, 21, "NEW: %s", tankLowEditValue.c_str());

    lcd4(
        " LOW WATER SETPT   ",
        l2, l3,
        "*=BACK   #=SAVE    "
    );
}

static void ui_showTankHigh() {
    char l2[21], l3[21];
    snprintf(l2, 21, "CURRENT: %3dF", sys.tankHighSetpointF);
    snprintf(l3, 21, "NEW: %s", tankHighEditValue.c_str());

    lcd4(
        "HIGH WATER SETPT  ",
        l2, l3,
        "*=BACK   #=SAVE    "
    );
}

/* ============================================================
 *  SAFETY STATUS SCREEN
 * ============================================================ */
static void ui_showSafetyStatus() {
    char l2[21], l3[21];

    int tankIndex = (sys.probeRoleMap[PROBE_TANK] < sys.waterProbeCount)
                    ? sys.probeRoleMap[PROBE_TANK]
                    : 0;

    int tankF = (int)(sys.waterTempF[tankIndex] + 0.5);

    if (sys.safetyState != SAFETY_OK) {
        snprintf(l2, 21, "STATE: LOCKOUT");
        snprintf(l3, 21, "TANK: %3dF", tankF);
        lcd4(" SAFETY STATUS     ", l2, l3, "*=RESET            ");
    } else {
        snprintf(l2, 21, "STATE: OK");
        snprintf(l3, 21, "HIGH LIMIT: 190F");
        lcd4("SAFETY STATUS     ", l2, l3, "*=BACK             ");
    }
}

static void ui_showRunModeConfirmContinuous() {
    lcd4(
        "!!CONTINUOUS  MODE!!",
        "!IGNORES  TANK TEMP!",
        "!!NO AUTO SHUTDOWN!!",
        "   A:YES    B:NO    "
    );
}

/* ============================================================
 *  SEASONAL STATUS (read only; seasonal settings are edited
 *  in the dashboard Settings > Seasonal tab)
 * ============================================================ */
static void ui_showEnvMenu() {
    static const char* const seasonNames[] = {"SUMMER", "SPRING/FALL", "WINTER", "EXTREME COLD"};
    static const char* const modeNames[] = {"OFF", "USER", "AUTO"};
    char l2[21], l3[21];
    uint8_t season = static_cast<uint8_t>(sys.envActiveSeason);
    snprintf(l2, 21, "MODE: %s", sys.envSeasonMode < 3 ? modeNames[sys.envSeasonMode] : "?");
    snprintf(l3, 21, "ACTIVE: %s", season < 4 ? seasonNames[season] : "NONE");
    lcd4("SEASONAL STATUS", l2, l3, "EDIT IN DASHBOARD  *");
}

/* ============================================================
 *  SENSORS & NETWORK MENU (D)
 * ============================================================ */
static void ui_showSensorsMenu() {
    lcd4(
        "SENSORS & NETWORK ",
        "1: PROBE ROLES     ",
        "2: BME280 STATUS   ",
        "3: NETWORKING      "
    );
}

static void ui_showProbeRoleScreen(uint8_t role, uint8_t physIndex) {
    char l2[21], l3[21], l4[21];

    snprintf(l2, 21, "ROLE : %-16s", roleNames[role]);
    snprintf(l3, 21, "PROBE: %d", physIndex);

    if (physIndex < sys.waterProbeCount)
        snprintf(l4, 21, "TEMP : %4.1fF", sys.waterTempF[physIndex]);
    else
        snprintf(l4, 21, "TEMP: ---.-F");

    lcd4(
        "WATER PROBE ROLES       ",
        l2, l3, l4
    );
}

static void ui_showBME() {
    char l2[21], l3[21], l4[21];

    if (!sys.envSensorOK) {
        lcd4(
            "BME280 ERROR      ",
            "CHECK WIRING      ",
            "                   ",
            "*=BACK             "
        );
        return;
    }

    if (sys.envUnitsMetric) {
        snprintf(l2, 21, "OUT TEMP:      %3.1fC", (sys.envTempF - 32.0f) * 5.0f / 9.0f);
        snprintf(l4, 21, "PRESSURE:   %5.1fkPa", sys.envPressure / 10.0f);
    } else {
        snprintf(l2, 21, "OUT TEMP:      %3.1fF", sys.envTempF);
        snprintf(l4, 21, "PRESSURE:  %5.2finHg", sys.envPressure * 0.02953f);
    }
    snprintf(l3, 21, "HUMIDITY:      %2.1f%%", sys.envHumidity);

    lcd4(
        "BME280 STATUS      ",
        l2, l3, l4
    );
}

static void ui_showNetworkingMenu() {
    lcd4(
        "NETWORKING        ",
        "1: NETWORK INFO    ",
        "2: FACTORY RESET   ",
        "3: OTA UPDATE      "
    );
}

/* ============================================================
 *  OTA UPDATE SCREENS
 * ============================================================ */
static const char* otaStatusLine1 = "";
static const char* otaStatusLine2 = "";
static const char otaCheckFailedText[] = "GITHUB CHECK FAILED";

static void ui_setOtaStatus(const char* line1, const char* line2) {
    otaStatusLine1 = line1;
    otaStatusLine2 = line2;
    uiState = UI_OTA_STATUS;
}

static void ui_showOtaStatus() {
    char l3[21];
    if (otaStatusLine2 == otaCheckFailedText && ota_checkError()[0] != '\0') {
        snprintf(l3, 21, "%s", ota_checkError());
    } else if (ota_installError()[0] != '\0') {
        snprintf(l3, 21, "%s", ota_installError());
    } else {
        snprintf(l3, 21, "THIS: V%s", ota_currentVersion());
    }
    lcd4(otaStatusLine1, otaStatusLine2, l3, "*=BACK             ");
}

static void ui_showOtaConfirm() {
    char l1[21], l2[21];
    snprintf(l1, 21, "UPDATE: V%s", ota_latestVersion());
    snprintf(l2, 21, "THIS: V%s", ota_currentVersion());
    lcd4(l1, l2, "BOILER WILL IDLE   ", "A:UPDATE  B:CANCEL ");
}

static void ui_otaProgress(int percent) {
    char l3[21];
    snprintf(l3, 21, "DOWNLOADING %3d%%", percent);
    lcd4("INSTALLING UPDATE  ", "DO NOT POWER OFF   ", l3, "BOILER IS IDLE     ");
}

static void ui_otaCheck() {
    lcd4("OTA UPDATE         ", "CHECKING GITHUB... ", "                   ", "                   ");

    switch (ota_checkForUpdate()) {
        case OTA_CHECK_NEWER:
            uiState = UI_OTA_CONFIRM;
            break;
        case OTA_CHECK_UP_TO_DATE:
            ui_setOtaStatus("OTA UPDATE         ", "ALREADY UP TO DATE ");
            break;
        case OTA_CHECK_NO_WIFI:
            ui_setOtaStatus("OTA UPDATE         ", "WIFI NOT CONNECTED ");
            break;
        default:
            ui_setOtaStatus("OTA UPDATE         ", otaCheckFailedText);
            break;
    }
}

static void ui_otaInstall() {
    ui_otaProgress(0);

    // ota_install only returns on failure; success reboots into the new firmware.
    switch (ota_install(ui_otaProgress)) {
        case OTA_INSTALL_WIFI_FW_OLD:
            ui_setOtaStatus("WIFI FW TOO OLD    ", "UPDATE VIA USB     ");
            break;
        case OTA_INSTALL_DOWNLOAD_FAILED:
            ui_setOtaStatus("UPDATE FAILED      ", "DOWNLOAD ERROR     ");
            break;
        case OTA_INSTALL_VERIFY_FAILED:
            ui_setOtaStatus("UPDATE FAILED      ", "FILE CHECK ERROR   ");
            break;
        default:
            ui_setOtaStatus("UPDATE FAILED      ", "INSTALL ERROR      ");
            break;
    }
}

static bool ui_wifi_is_unconfigured() {
    return !runtimeCreds.hasCredentials;
}

static void ui_showNetworkInfo() {
    char l2[21], l3[21], l4[21];

    if (ui_wifi_is_unconfigured()) {
        lcd4(
            "NETWORK INFO      ",
            "NO WIFI CONFIG    ",
            "RUN SETUP AP      ",
            "*=BACK             "
        );
        return;
    }

    if (!sys.wifiOK) {
        lcd4(
            "NETWORK INFO      ",
            "WIFI: NOT CONN    ",
            "CHECK ROUTER      ",
            "*=BACK             "
        );
        return;
    }

    IPAddress ip = wifi_prov_cachedIP();
    int32_t rssi = wifi_prov_cachedRSSI();

    snprintf(l2, 21, "IP:%3d.%3d.%3d.%3d", ip[0], ip[1], ip[2], ip[3]);
    snprintf(l3, 21, "WIFI: CONNECTED");
    if (rssi == 0) snprintf(l4, 21, "RSSI: ---  *=BACK");
    else snprintf(l4, 21, "RSSI:%4lddBm *=BACK", static_cast<long>(rssi));

    lcd4(
        "NETWORK INFO      ",
        l2, l3, l4
    );
}

static void ui_showNetFactoryResetConfirm1() {
    lcd4(
        "RESET NETWORK?    ",
        "WIFI/MQTT         ",
        "A: YES            ",
        "B: NO             "
    );
}

static void ui_showNetFactoryResetConfirm2() {
    lcd4(
        "CONFIRM RESET     ",
        "THIS ERASES ALL   ",
        "A: CONFIRM        ",
        "B: CANCEL         "
    );
}

/* ============================================================
 *  PUBLIC: HANDLE KEYPAD INPUT
 * ============================================================ */
void ui_handleKey(char k, double exhaustF, int fanPercent)
{
    if (!k) return;

    // Only a dark LCD swallows the first key (no LCD: the matrices are on).
    bool waking = lcdOnline && !lcdAlertActive() &&
                  millis() - lcdLastActivityMs >= LCD_SLEEP_MS;
    lcdLastActivityMs = millis();
    lcdEnsureReady();
    uiNeedRedraw = true;
    if (waking) return;

    /* GLOBAL EMBER GUARDIAN RESET HANDLER */
    if (sys.emberGuardianLatched) {
        if (k == '*') {

            sys.emberGuardianActive      = false;
            sys.emberGuardianLatched     = false;
            sys.emberGuardianTimerActive = false;
            sys.emberGuardianStartMs     = 0;

            sys.boostActive  = false;
            sys.boostStartMs = 0;
            sys.burnState    = BURN_IDLE;

            uiState = UI_HOME;
            return;
        }
    }

    /* EXHAUST PROBE FALLBACK ACKNOWLEDGEMENT */
    if (sys.exhaustFallbackActive) {
        if (k == '*') {
            burnengine_resetSensorFault();
            sys.exhaustFallbackActive = false;
            sys.sensorFaultMask &= (uint8_t)~SENSOR_FAULT_EXHAUST;
            uiState = UI_HOME;
        }
        return;
    }

    /* GLOBAL SAFETY LOCKOUT HANDLER */
    if (sys.safetyState != SAFETY_OK) {
        if (k == '*') {
            burnengine_resetSensorFault();
            sys.safetyState = SAFETY_OK;
            sys.sensorFaultMask = 0;
            sys.burnState   = BURN_IDLE;
            uiState         = UI_HOME;
        }
        return;
    }

    /* MAIN UI STATE MACHINE */
    switch (uiState)
    {
        /* HOME SCREEN */
        case UI_HOME:
            switch (k) {
                case 'A': uiState = UI_COMBUSTION_MENU; break;
                case 'B': uiState = UI_BOILER_MENU;     break;
                case 'C': uiState = UI_ENV_MENU;        break;
                case 'D': uiState = UI_SENSORS_MENU;    break;
                case '0': panel_toggleBoardMatrix();   break;  // shield over the board's LED matrix
                default: break;
            }
            break;

        /* COMBUSTION MENU */
        case UI_COMBUSTION_MENU:
            switch (k) {
                case '1':
                    newSetpointValue = "";
                    uiState = UI_SETPOINT;
                    break;

                case '2':
                    uiState = UI_CLAMP_DEADBAND_MENU;
                    break;

                case '3':
                    uiState = UI_DEADZONE_FAN;
                    break;

                case '4':
                    uiState = UI_EMBER_GUARD_MENU;
                    break;

                case '*':
                case '#':
                    uiState = UI_HOME;
                    break;
            }
            break;

        /* DEADZONE FAN SUBMENU */
        case UI_DEADZONE_FAN:
            switch (k) {
                case '1':
                    sys.deadzoneFanMode = 1;
                    eeprom_saveDeadzone(1);
                    uiState = UI_COMBUSTION_MENU;
                    break;

                case '2':
                    sys.deadzoneFanMode = 0;
                    eeprom_saveDeadzone(0);
                    uiState = UI_COMBUSTION_MENU;
                    break;

                case '*':
                case '#':
                    uiState = UI_COMBUSTION_MENU;
                    break;
            }
            break;

        /* CLAMP & DEADBAND SUBMENU */
        case UI_CLAMP_DEADBAND_MENU:
            switch (k) {
                case '1':
                    clampMinEditValue = "";
                    uiState = UI_CLAMP_MIN;
                    break;

                case '2':
                    clampMaxEditValue = "";
                    uiState = UI_CLAMP_MAX;
                    break;

                case '3':
                    deadbandEditValue = "";
                    uiState = UI_DEADBAND;
                    break;

                case '4':
                    boostTimeEditValue = "";
                    uiState = UI_BOOST_TIME;
                    break;

                case '*':
                case '#':
                    uiState = UI_COMBUSTION_MENU;
                    break;
            }
            break;

        /* EXHAUST SETPOINT EDIT */
        case UI_SETPOINT:
            if (k >= '0' && k <= '9') {
                newSetpointValue += k;
            }
            else if (k == '#') {
                if (newSetpointValue.length()) {
                    int v = newSetpointValue.toInt();
                    if (v < 200) v = 200;
                    if (v > 900) v = 900;
                    sys.exhaustSetpoint = v;
                    eeprom_saveSetpoint(v);
                }
                newSetpointValue = "";
                uiState = UI_COMBUSTION_MENU;
            }
            else if (k == '*') {
                newSetpointValue = "";
                uiState = UI_COMBUSTION_MENU;
            }
            break;

        /* CLAMP MIN EDIT */
        case UI_CLAMP_MIN:
            if (k >= '0' && k <= '9') {
                clampMinEditValue += k;
            }
            else if (k == '#') {
                if (clampMinEditValue.length()) {
                    int v = clampMinEditValue.toInt();
                    if (v < 0) v = 0;
                    if (v > 100) v = 100;
                    sys.clampMinPercent = v;
                    eeprom_saveClampMin(v);
                }
                clampMinEditValue = "";
                uiState = UI_CLAMP_DEADBAND_MENU;
            }
            else if (k == '*') {
                clampMinEditValue = "";
                uiState = UI_CLAMP_DEADBAND_MENU;
            }
            break;

        /* CLAMP MAX EDIT */
        case UI_CLAMP_MAX:
            if (k >= '0' && k <= '9') {
                clampMaxEditValue += k;
            }
            else if (k == '#') {
                if (clampMaxEditValue.length()) {
                    int v = clampMaxEditValue.toInt();
                    if (v < 0) v = 0;
                    if (v > 100) v = 100;
                    sys.clampMaxPercent = v;
                    eeprom_saveClampMax(v);
                }
                clampMaxEditValue = "";
                uiState = UI_CLAMP_DEADBAND_MENU;
            }
            else if (k == '*') {
                clampMaxEditValue = "";
                uiState = UI_CLAMP_DEADBAND_MENU;
            }
            break;

        /* DEADBAND EDIT */
        case UI_DEADBAND:
            if (k >= '0' && k <= '9') {
                deadbandEditValue += k;
            }
            else if (k == '#') {
                if (deadbandEditValue.length()) {
                    int v = deadbandEditValue.toInt();
                    if (v < 1) v = 1;
                    if (v > 100) v = 100;
                    sys.deadbandF = v;
                    eeprom_saveDeadband(v);
                }
                deadbandEditValue = "";
                uiState = UI_CLAMP_DEADBAND_MENU;
            }
            else if (k == '*') {
                deadbandEditValue = "";
                uiState = UI_CLAMP_DEADBAND_MENU;
            }
            break;

        /* BOOST TIME EDIT */
        case UI_BOOST_TIME:
            if (k >= '0' && k <= '9') {
                boostTimeEditValue += k;
            }
            else if (k == '#') {
                if (boostTimeEditValue.length()) {
                    int v = boostTimeEditValue.toInt();
                    if (v < 0) v = 0;
                    if (v > 600) v = 600;

                    sys.boostTimeSeconds = v;
                    eeprom_saveBoostTime(sys.boostTimeSeconds);
                }

                boostTimeEditValue = "";
                uiState = UI_CLAMP_DEADBAND_MENU;
            }
            else if (k == '*') {
                boostTimeEditValue = "";
                uiState = UI_CLAMP_DEADBAND_MENU;
            }
            break;

        /* EMBER GUARDIAN MENU */
        case UI_EMBER_GUARD_MENU:
            switch (k) {
                case '1':
                    emberGuardianEditValue = "";
                    uiState = UI_EMBER_GUARD_TIMER;
                    break;

                case '2':
                    flueLowEditValue = "";
                    uiState = UI_FLUE_LOW;
                    break;

                case '3':
                    flueRecEditValue = "";
                    uiState = UI_FLUE_REC;
                    break;

                case '*':
                case '#':
                    uiState = UI_COMBUSTION_MENU;
                    break;
            }
            break;

        /* EMBER GUARD TIMER EDIT */
        case UI_EMBER_GUARD_TIMER:
            if (k >= '0' && k <= '9') {
                emberGuardianEditValue += k;
            }
            else if (k == '#') {
                if (emberGuardianEditValue.length()) {
                    int v = emberGuardianEditValue.toInt();
                    if (v < 1) v = 1;
                    if (v > 120) v = 120;
                    sys.emberGuardianTimerMinutes = v;
                    eeprom_saveEmberGuardianMinutes(v);
                }
                emberGuardianEditValue = "";
                uiState = UI_EMBER_GUARD_MENU;
            }
            else if (k == '*') {
                emberGuardianEditValue = "";
                uiState = UI_EMBER_GUARD_MENU;
            }
            break;

        /* FLUE LOW EDIT */
        case UI_FLUE_LOW:
            if (k >= '0' && k <= '9') {
                flueLowEditValue += k;
            }
            else if (k == '#') {
                if (flueLowEditValue.length()) {
                    int v = flueLowEditValue.toInt();
                    if (v < 50) v = 50;
                    if (v > 500) v = 500;
                    sys.flueLowThreshold = v;
                    eeprom_saveFlueLow(v);
                }
                flueLowEditValue = "";
                uiState = UI_EMBER_GUARD_MENU;
            }
            else if (k == '*') {
                flueLowEditValue = "";
                uiState = UI_EMBER_GUARD_MENU;
            }
            break;

        /* FLUE RECOVERY EDIT */
        case UI_FLUE_REC:
            if (k >= '0' && k <= '9') {
                flueRecEditValue += k;
            }
            else if (k == '#') {
                if (flueRecEditValue.length()) {
                    int v = flueRecEditValue.toInt();
                    if (v < 50) v = 50;
                    if (v > 500) v = 500;
                    sys.flueRecoveryThreshold = v;
                    eeprom_saveFlueRecovery(v);
                }
                flueRecEditValue = "";
                uiState = UI_EMBER_GUARD_MENU;
            }
            else if (k == '*') {
                flueRecEditValue = "";
                uiState = UI_EMBER_GUARD_MENU;
            }
            break;

        /* BOILER CONTROL MENU */
        case UI_BOILER_MENU:
            switch (k) {
                case '1':
                    uiState = UI_RUNMODE;
                    break;

                case '2':
                    tankLowEditValue = "";
                    uiState = UI_TANK_LOW;
                    break;

                case '3':
                    tankHighEditValue = "";
                    uiState = UI_TANK_HIGH;
                    break;

                case '4':
                    uiState = UI_SAFETY_STATUS;
                    break;

                case '*':
                case '#':
                    uiState = UI_HOME;
                    break;
            }
            break;

        /* RUN MODE MENU */
        case UI_RUNMODE:
            switch (k) {
                case '1':
                    uiState = UI_RUNMODE_CONFIRM_CONTINUOUS;
                    uiNeedRedraw = true;
                    break;

                case '2':
                    sys.controlMode = RUNMODE_AUTO_TANK;
                    eeprom_saveRunMode(RUNMODE_AUTO_TANK);
                    uiState = UI_RUNMODE;
                    uiNeedRedraw = true;
                    break;

                case '*':
                case '#':
                    uiState = UI_BOILER_MENU;
                    uiNeedRedraw = true;
                    break;
            }
            break;

        /* CONFIRM CONTINUOUS MODE */
        case UI_RUNMODE_CONFIRM_CONTINUOUS:
            switch (k) {
                case 'A':
                    sys.controlMode = RUNMODE_CONTINUOUS;
                    eeprom_saveRunMode(RUNMODE_CONTINUOUS);
                    uiState = UI_RUNMODE;
                    uiNeedRedraw = true;
                    break;

                case 'B':
                case '*':
                    uiState = UI_RUNMODE;
                    uiNeedRedraw = true;
                    break;
            }
            break;

        /* TANK LOW EDIT */
        case UI_TANK_LOW:
            if (k >= '0' && k <= '9') {
                tankLowEditValue += k;
            }
            else if (k == '#') {
                if (tankLowEditValue.length()) {
                    int v = tankLowEditValue.toInt();
                    if (v < 60) v = 60;
                    if (v > 200) v = 200;
                    sys.tankLowSetpointF = v;
                    eeprom_saveTankLow(v);
                }
                tankLowEditValue = "";
                uiState = UI_BOILER_MENU;
            }
            else if (k == '*') {
                tankLowEditValue = "";
                uiState = UI_BOILER_MENU;
            }
            break;

        /* TANK HIGH EDIT */
        case UI_TANK_HIGH:
            if (k >= '0' && k <= '9') {
                tankHighEditValue += k;
            }
            else if (k == '#') {
                if (tankHighEditValue.length()) {
                    int v = tankHighEditValue.toInt();
                    if (v < 80) v = 80;
                    if (v > 210) v = 210;
                    sys.tankHighSetpointF = v;
                    eeprom_saveTankHigh(v);
                }
                tankHighEditValue = "";
                uiState = UI_BOILER_MENU;
            }
            else if (k == '*') {
                tankHighEditValue = "";
                uiState = UI_BOILER_MENU;
            }
            break;

        /* SAFETY STATUS */
        case UI_SAFETY_STATUS:
            if (k == '*' || k == '#') {
                uiState = UI_BOILER_MENU;
            }
            break;

        /* SEASONAL STATUS (read only; edit in the dashboard) */
        case UI_ENV_MENU:
            if (k == '*' || k == '#') uiState = UI_HOME;
            break;

        /* SENSORS & NETWORK */
        case UI_SENSORS_MENU:
            switch (k) {
                case '1':
                    selectedRole = 0;
                    selectedPhys = sys.probeRoleMap[selectedRole];
                    uiState = UI_WATER_PROBE_MENU;
                    break;

                case '2':
                    uiState = UI_BME_SCREEN;
                    break;

                case '3':
                    uiState = UI_NETWORKING;
                    break;

                case '*':
                case '#':
                    uiState = UI_HOME;
                    break;
            }
            break;

        /* WATER PROBE ROLE ASSIGNMENT */
        case UI_WATER_PROBE_MENU:
            switch (k) {
                case '0': case '1': case '2': case '3':
                case '4': case '5': case '6': case '7':
                    selectedRole = (uint8_t)(k - '0');
                    if (selectedRole >= PROBE_ROLE_COUNT)
                        selectedRole = PROBE_ROLE_COUNT - 1;
                    selectedPhys = sys.probeRoleMap[selectedRole];
                    break;

                case 'A':
                    if (selectedPhys > 0)
                        selectedPhys--;
                    break;

                case 'B':
                    if (selectedPhys + 1 < sys.waterProbeCount)
                        selectedPhys++;
                    break;

                case '#':
                    if (selectedRole == PROBE_TANK) {
                        sensors_setTankProbe(selectedPhys);
                    } else {
                        sys.probeRoleMap[selectedRole] = selectedPhys;
                        eeprom_saveProbeRoles();
                    }
                    break;

                case '*':
                    uiState = UI_SENSORS_MENU;
                    break;
            }
            break;

        /* BME280 SCREEN */
        case UI_BME_SCREEN:
            if (k == '*' || k == '#') {
                uiState = UI_SENSORS_MENU;
            }
            break;

        /* NETWORKING MENU */
        case UI_NETWORKING:
            switch (k) {
                case '1':
                    uiState = UI_NETWORK_INFO;
                    break;

                case '2':
                    uiState = UI_NET_FACTORY_RESET_CONFIRM_1;
                    break;

                case '3':
                    ui_otaCheck();
                    break;

                case '*':
                case '#':
                    uiState = UI_SENSORS_MENU;
                    break;
            }
            break;

        /* OTA CONFIRMATION */
        case UI_OTA_CONFIRM:
            switch (k) {
                case 'A':
                    ui_otaInstall();
                    break;

                case 'B':
                case '*':
                case '#':
                    uiState = UI_NETWORKING;
                    break;
            }
            break;

        /* OTA RESULT */
        case UI_OTA_STATUS:
            if (k == '*' || k == '#') {
                ota_clearActive();
                uiState = UI_NETWORKING;
            }
            break;

        /* NETWORK INFO */
        case UI_NETWORK_INFO:
            if (k == '*' || k == '#') {
                uiState = UI_NETWORKING;
            }
            break;

        /* NETWORK RESET CONFIRMATION (STEP 1) */
        case UI_NET_FACTORY_RESET_CONFIRM_1:
            switch (k) {
                case 'A':
                    uiState = UI_NET_FACTORY_RESET_CONFIRM_2;
                    break;

                case 'B':
                case '*':
                case '#':
                    uiState = UI_NETWORKING;
                    break;
            }
            break;

        /* NETWORK RESET CONFIRMATION (STEP 2) */
        case UI_NET_FACTORY_RESET_CONFIRM_2:
            switch (k) {
                case 'A':
                    wifi_prov_factoryReset();
                    uiState = UI_NETWORKING;
                    break;

                case 'B':
                case '*':
                case '#':
                    uiState = UI_NETWORKING;
                    break;
            }
            break;
    }
}

/* ============================================================
 *  PUBLIC: RENDER SCREEN BASED ON STATE
 * ============================================================ */
void ui_showScreen(UIState st, double exhaustF, int fanPercent)
{
    switch (st)
    {
        /* HOME */
        case UI_HOME:
            ui_showHome(exhaustF, fanPercent);
            break;

        /* COMBUSTION */
        case UI_COMBUSTION_MENU:        ui_showCombustionMenu(); break;
        case UI_SETPOINT:               ui_showSetpoint(); break;
        case UI_CLAMP_DEADBAND_MENU:    ui_showClampDeadbandMenu(); break;
        case UI_CLAMP_MIN:              ui_showClampMin(); break;
        case UI_CLAMP_MAX:              ui_showClampMax(); break;
        case UI_DEADBAND:               ui_showDeadband(); break;
        case UI_DEADZONE_FAN:           ui_showDeadzoneFanMenu(); break;
        case UI_EMBER_GUARD_MENU:       ui_showEmberGuardianMenu(); break;
        case UI_EMBER_GUARD_TIMER:      ui_showEmberGuardianTimer(); break;
        case UI_FLUE_LOW:               ui_showFlueLow(); break;
        case UI_FLUE_REC:               ui_showFlueRec(); break;
        case UI_BOOST_TIME:             ui_showBoostTime(); break;

        /* BOILER CONTROL */
        case UI_BOILER_MENU:            ui_showBoilerMenu(); break;
        case UI_RUNMODE:                ui_showRunMode(); break;
        case UI_TANK_LOW:               ui_showTankLow(); break;
        case UI_TANK_HIGH:              ui_showTankHigh(); break;
        case UI_SAFETY_STATUS:          ui_showSafetyStatus(); break;
        case UI_RUNMODE_CONFIRM_CONTINUOUS:
            ui_showRunModeConfirmContinuous();
            break;

        /* SEASONAL STATUS */
        case UI_ENV_MENU:               ui_showEnvMenu(); break;

        /* SENSORS & NETWORK */
        case UI_SENSORS_MENU:                   ui_showSensorsMenu(); break;
        case UI_WATER_PROBE_MENU:               ui_showProbeRoleScreen(selectedRole, selectedPhys); break;
        case UI_BME_SCREEN:                     ui_showBME(); break;
        case UI_NETWORKING:                     ui_showNetworkingMenu(); break;
        case UI_NETWORK_INFO:                   ui_showNetworkInfo(); break;
        case UI_NET_FACTORY_RESET_CONFIRM_1:    ui_showNetFactoryResetConfirm1(); break;
        case UI_NET_FACTORY_RESET_CONFIRM_2:    ui_showNetFactoryResetConfirm2(); break;
        case UI_OTA_CONFIRM:                    ui_showOtaConfirm(); break;
        case UI_OTA_STATUS:                     ui_showOtaStatus(); break;

        default:
            ui_showHome(exhaustF, fanPercent);
            break;
    }
}
