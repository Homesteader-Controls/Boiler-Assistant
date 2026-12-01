// Host tests for the burn engine and fan control (BurnEngine.cpp, FanControl.cpp).
// Each test runs in its own process (see tools/run_tests.py), so the modules'
// internal state starts fresh every time.
//
//   tests.exe --list     print test names
//   tests.exe <name>     run one test; exit code 0 = pass
#include "FakeBoard.h"

#include "BurnEngine.h"
#include "FanControl.h"
#include "FanDimmer.h"
#include "Pinout.h"
#include "SystemData.h"

/* ------------------------------------------------------------------ */
/*  Minimal test framework                                             */
/* ------------------------------------------------------------------ */
struct TestCase { const char* name; void (*run)(); };
static TestCase registry[64];
static int registered = 0;
static int failures = 0;

struct Register {
    Register(const char* name, void (*run)()) { registry[registered++] = {name, run}; }
};
#define TEST(name) static void name(); static Register register_##name(#name, name); static void name()

static void report();
#define CHECK(cond) do { if (!(cond)) { \
    printf("  FAIL line %d: %s\n", __LINE__, #cond); report(); ++failures; } } while (0)

/* ------------------------------------------------------------------ */
/*  Rig: one boiler, driven the way loop() drives the real firmware    */
/* ------------------------------------------------------------------ */
static const unsigned long PASS_MS = 100;  // simulated time per loop() pass

struct Rig {
    double exhaustF = 100.0;    // cold flue
    bool exhaustWorking = true;
    bool tankFitted = false;
    double tankF = 160.0;
    bool tankWorking = true;
    int fan = 0;

    explicit Rig(RunMode mode) {
        systemdata_init();
        sys.controlMode = mode;
        sys.exhaustSetpoint = 450;  // HOLD band 440-460 F
        sys.deadbandF = 20;
        sys.clampMinPercent = 20;
        sys.clampMaxPercent = 80;
        sys.deadzoneFanMode = 0;    // fan allowed off in HOLD
        sys.boostTimeSeconds = 60;
        sys.boostFanPercent = 70;
        sys.damperDelaySeconds = 0;
        sys.tankLowSetpointF = 150;
        sys.tankHighSetpointF = 175;
        sys.emberGuardianTimerMinutes = 1;
        sys.flueLowThreshold = 200;
        sys.flueRecoveryThreshold = 250;
        sys.envAutoSeasonEnabled = false;
        sys.selfCleanEnabled = false;
        sys.safetyState = SAFETY_OK;
        refreshSensors();
        burnengine_init();
        fancontrol_init();
    }

    void fitTank(double f) {
        tankFitted = true;
        tankF = f;
        sys.waterProbeCount = 1;
        sys.probeRoleMap[PROBE_TANK] = 0;
        refreshSensors();
    }

    // What Sensors.cpp would leave in sys for the current readings.
    void refreshSensors() {
        unsigned long now = fake::nowMs;
        if (exhaustWorking) {
            sys.exhaustSensorOK = true;
            sys.exhaustLastGoodMs = now;
            sys.exhaustRawF = static_cast<float>(exhaustF);
            sys.exhaustSmoothF = static_cast<float>(exhaustF);
        } else {
            sys.exhaustSensorOK = false;  // last good reading and time are kept
        }
        if (tankFitted) {
            if (tankWorking) {
                sys.waterTempF[0] = static_cast<float>(tankF);
                sys.waterTempLastGoodMs[0] = now;
            } else if (now - sys.waterTempLastGoodMs[0] > 10000UL) {
                sys.waterTempF[0] = NAN;  // Sensors.cpp marks a silent probe missing after 10 s
            }
        }
    }

    // One control pass, in the order loop() runs it.
    void step() {
        fake::nowMs += PASS_MS;
        refreshSensors();
        int demand = burnengine_compute();
        sys.fanDemand = demand;
        fan = fan_dimmer_setPercent(fancontrol_apply(demand));
        sys.fanFinal = fan;
    }

    void runFor(unsigned long ms) {
        for (unsigned long t = 0; t < ms; t += PASS_MS) step();
    }

    bool damperOpen() const { return fake::pins[PIN_DAMPER] == LOW; }  // relay is active LOW

    // Burn through BOOST into HOLD with the flue at setpoint.
    void reachHold() {
        exhaustF = 300;
        runFor(60000UL + PASS_MS);  // BOOST time
        exhaustF = 450;
        runFor(2000);
    }
};

static const char* stateName(BurnState s) {
    switch (s) {
        case BURN_IDLE: return "IDLE";
        case BURN_RAMP: return "RAMP";
        case BURN_HOLD: return "HOLD";
        case BURN_BOOST: return "BOOST";
        case BURN_EMBER_GUARD: return "EMBER_GUARD";
    }
    return "?";
}

static void report() {
    printf("       state=%s safety=%d fan=%d%% damper=%s t=%lus\n",
           stateName(sys.burnState), static_cast<int>(sys.safetyState), fake::fanPercent,
           fake::pins[PIN_DAMPER] == LOW ? "open" : "closed", fake::nowMs / 1000UL);
}

/* ------------------------------------------------------------------ */
/*  Start-up and normal Auto Tank cycle                                */
/* ------------------------------------------------------------------ */
TEST(damper_is_closed_at_boot) {
    Rig rig(RUNMODE_AUTO_TANK);
    CHECK(!rig.damperOpen());
}

TEST(auto_tank_stays_idle_while_tank_is_warm) {
    Rig rig(RUNMODE_AUTO_TANK);
    rig.fitTank(160);  // between Tank low (150) and Tank high (175)
    rig.runFor(10000);
    CHECK(sys.burnState == BURN_IDLE);
    CHECK(rig.fan == 0);
    CHECK(!rig.damperOpen());
}

TEST(auto_tank_starts_boost_when_tank_drops_below_low) {
    Rig rig(RUNMODE_AUTO_TANK);
    rig.fitTank(140);
    rig.step();
    CHECK(sys.burnState == BURN_BOOST);
    CHECK(rig.damperOpen());
    CHECK(rig.fan == 70);  // BOOST fan
}

TEST(damper_delay_keeps_fan_off_then_boosts) {
    Rig rig(RUNMODE_AUTO_TANK);
    sys.damperDelaySeconds = 10;
    rig.fitTank(140);
    rig.runFor(5000);
    CHECK(sys.burnState == BURN_BOOST);
    CHECK(rig.damperOpen());
    CHECK(rig.fan == 0);
    rig.runFor(5200);
    CHECK(rig.fan == 70);
}

TEST(boost_hands_over_to_ramp_then_hold) {
    Rig rig(RUNMODE_AUTO_TANK);
    rig.fitTank(140);
    rig.exhaustF = 300;
    rig.runFor(30000);
    CHECK(sys.burnState == BURN_BOOST);
    rig.runFor(30200);
    CHECK(sys.burnState == BURN_RAMP);
    CHECK(rig.fan > 70 && rig.fan < 80);  // ramp limiter: 3% per 100 ms up from BOOST
    rig.runFor(1000);
    CHECK(rig.fan == 80);  // cool flue: RAMP settles at the max clamp
    rig.exhaustF = 445;    // inside the HOLD entry point (setpoint - half band)
    rig.step();
    CHECK(sys.burnState == BURN_HOLD);
    CHECK(rig.damperOpen());
}

TEST(auto_tank_stops_when_tank_reaches_high) {
    Rig rig(RUNMODE_AUTO_TANK);
    rig.fitTank(140);
    rig.reachHold();
    CHECK(sys.burnState == BURN_HOLD);
    rig.tankF = 176;
    rig.runFor(500);
    CHECK(sys.burnState == BURN_IDLE);
    CHECK(rig.fan == 0);
    CHECK(!rig.damperOpen());
    CHECK(fake::burnsRecorded == 1);
    CHECK(sys.safetyState == SAFETY_OK);
}

/* ------------------------------------------------------------------ */
/*  Safety                                                             */
/* ------------------------------------------------------------------ */
TEST(tank_high_limit_locks_out_auto_tank_until_reset) {
    Rig rig(RUNMODE_AUTO_TANK);
    rig.fitTank(140);
    rig.reachHold();
    rig.tankF = 190;  // TANK_HARD_LIMIT_F
    rig.step();
    CHECK(sys.safetyState == SAFETY_HIGHTEMP);
    CHECK(sys.burnState == BURN_IDLE);
    CHECK(rig.fan == 0);
    CHECK(!rig.damperOpen());
    rig.tankF = 140;  // cooled below Tank low: still locked out
    rig.runFor(60000);
    CHECK(sys.safetyState == SAFETY_HIGHTEMP);
    CHECK(rig.fan == 0);
    CHECK(!rig.damperOpen());
    burnengine_resetAlarms();
    rig.step();
    CHECK(sys.safetyState == SAFETY_OK);
    CHECK(sys.burnState == BURN_BOOST);
}

TEST(tank_probe_loss_stops_auto_tank_after_60_seconds) {
    Rig rig(RUNMODE_AUTO_TANK);
    rig.fitTank(140);
    rig.reachHold();
    rig.tankWorking = false;
    rig.runFor(30000);
    CHECK(sys.safetyState == SAFETY_OK);  // not yet confirmed
    rig.runFor(40000);
    CHECK(sys.safetyState == SAFETY_SENSOR_FAULT);
    CHECK((sys.sensorFaultMask & SENSOR_FAULT_TANK) != 0);
    CHECK(rig.fan == 0);
    CHECK(!rig.damperOpen());
}

TEST(exhaust_probe_failure_runs_fan_at_max_clamp) {
    Rig rig(RUNMODE_AUTO_TANK);
    rig.fitTank(140);
    rig.reachHold();
    rig.exhaustWorking = false;
    rig.runFor(1500);
    CHECK(rig.fan == 80);  // max clamp while the fault is being confirmed
    CHECK(!sys.exhaustFallbackActive);
    rig.runFor(60000);
    CHECK(sys.exhaustFallbackActive);
    CHECK((sys.sensorFaultMask & SENSOR_FAULT_EXHAUST) != 0);
    CHECK(sys.safetyState == SAFETY_OK);  // the burn keeps going on the fallback
    CHECK(rig.fan == 80);
    CHECK(rig.damperOpen());
}

TEST(ember_guardian_shuts_down_after_fire_goes_out) {
    Rig rig(RUNMODE_AUTO_TANK);
    rig.fitTank(140);
    rig.reachHold();
    rig.exhaustF = 150;  // below Flue low (200): the fire is out
    rig.runFor(70000);   // 15 s confirm + 1 minute timer not yet over
    CHECK(sys.burnState != BURN_EMBER_GUARD);
    CHECK(rig.fan > 0);
    rig.runFor(10000);
    CHECK(sys.burnState == BURN_EMBER_GUARD);
    CHECK(sys.emberGuardianLatched);
    CHECK(rig.fan == 0);
    CHECK(!rig.damperOpen());
    rig.runFor(300000);  // tank still below Tank low: no automatic restart
    CHECK(sys.burnState == BURN_EMBER_GUARD);
    CHECK(rig.fan == 0);
}

TEST(firmware_update_forces_safe_idle) {
    Rig rig(RUNMODE_AUTO_TANK);
    rig.fitTank(140);
    rig.reachHold();
    fake::otaActive = true;
    rig.step();
    CHECK(sys.burnState == BURN_IDLE);
    CHECK(rig.fan == 0);
    CHECK(!rig.damperOpen());
}

/* ------------------------------------------------------------------ */
/*  Continuous mode (power-switched installs)                          */
/* ------------------------------------------------------------------ */
TEST(continuous_mode_starts_boost_at_power_up) {
    Rig rig(RUNMODE_CONTINUOUS);
    rig.step();
    CHECK(sys.burnState == BURN_BOOST);
    CHECK(rig.fan == 70);
    CHECK(rig.damperOpen());
}

TEST(continuous_mode_runs_without_a_tank_probe) {
    Rig rig(RUNMODE_CONTINUOUS);
    rig.reachHold();
    rig.runFor(300000);
    CHECK(sys.safetyState == SAFETY_OK);
    CHECK(sys.burnState == BURN_HOLD);
    CHECK(rig.damperOpen());
}

// Continuous mode relies on the boiler's own controls to cut power, but a
// fitted tank probe still enforces the controller's own high limit.
TEST(continuous_mode_stops_at_tank_high_limit_when_probe_fitted) {
    Rig rig(RUNMODE_CONTINUOUS);
    rig.fitTank(160);
    rig.reachHold();
    CHECK(sys.burnState == BURN_HOLD);
    rig.tankF = 190;  // TANK_HARD_LIMIT_F
    rig.step();
    CHECK(sys.safetyState == SAFETY_HIGHTEMP);
    CHECK(sys.burnState == BURN_IDLE);
    CHECK(rig.fan == 0);
    CHECK(!rig.damperOpen());
    rig.tankF = 150;  // cooled: Continuous must not restart on its own
    rig.runFor(60000);
    CHECK(sys.safetyState == SAFETY_HIGHTEMP);
    CHECK(rig.fan == 0);
    CHECK(!rig.damperOpen());
    burnengine_resetAlarms();
    rig.step();
    CHECK(sys.safetyState == SAFETY_OK);
    CHECK(sys.burnState == BURN_BOOST);
}

TEST(continuous_mode_keeps_running_when_its_tank_probe_fails) {
    Rig rig(RUNMODE_CONTINUOUS);
    rig.fitTank(160);
    rig.reachHold();
    rig.tankWorking = false;
    rig.runFor(120000);  // well past the 60 s Auto Tank fault confirmation
    CHECK(sys.safetyState == SAFETY_OK);
    CHECK(sys.burnState == BURN_HOLD);
    CHECK(rig.damperOpen());
}

/* ------------------------------------------------------------------ */
/*  Fan control                                                        */
/* ------------------------------------------------------------------ */
TEST(hot_flue_stops_fan_in_fan_off_mode_with_minimum_off_time) {
    Rig rig(RUNMODE_AUTO_TANK);
    rig.fitTank(140);
    rig.reachHold();
    rig.exhaustF = 470;  // above the HOLD band (460)
    rig.step();
    CHECK(rig.fan == 0);
    rig.exhaustF = 435;  // back below the band, still in HOLD
    rig.runFor(30000);
    CHECK(sys.burnState == BURN_HOLD);
    CHECK(rig.fan == 0);  // 60 s minimum off time
    rig.runFor(45000);
    CHECK(rig.fan > 0);
}

/* ------------------------------------------------------------------ */
int main(int argc, char** argv) {
    if (argc == 2 && strcmp(argv[1], "--list") == 0) {
        for (int i = 0; i < registered; ++i) printf("%s\n", registry[i].name);
        return 0;
    }
    if (argc == 2) {
        for (int i = 0; i < registered; ++i) {
            if (strcmp(argv[1], registry[i].name) == 0) {
                registry[i].run();
                return failures ? 1 : 0;
            }
        }
        printf("unknown test: %s\n", argv[1]);
        return 2;
    }
    printf("usage: %s --list | <test name>\n", argv[0]);
    return 2;
}
