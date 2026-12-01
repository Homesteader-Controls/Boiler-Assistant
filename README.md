# Boiler Assistant: VFD Version 1

**A low-cost draft fan controller for outdoor wood boilers, built entirely from off-the-shelf industrial parts.**

A PID temperature controller reads a thermocouple in the flue and sets the combustion fan speed through a variable frequency drive (VFD). A thermostat on the boiler water decides when the fan runs at all. The budget parts below come to roughly $240 at the time of writing.

This is the first and simplest Homesteader Controls build. For the microcontroller-based controller, with tank-based burn control, fire-out detection, data logging and a Wi-Fi dashboard, see [Boiler Assistant](https://github.com/Homesteader-Controls/Boiler-Assistant).

## How it works

| Part | Its job |
|---|---|
| Type-K thermocouple in the flue | Measures stack (flue) temperature. |
| AutomationDirect SOLO PID controller | Compares flue temperature with its setpoint and sends a 4–20 mA fan speed signal to the VFD. |
| VFD | Turns that signal into fan speed, with soft start and smooth ramping. |
| Water thermostat (Inkbird ITC-308 Wi-Fi, optional) | Switches power to the VFD, so the fan only runs when the boiler water needs heat. |

1. When the boiler water is below the thermostat setpoint, the thermostat's heat outlet powers the VFD.
2. The SOLO reads the flue temperature. Below its setpoint it speeds the fan up. As the flue reaches the setpoint it slows the fan down.
3. When the water reaches temperature, the thermostat cuts power to the VFD and the fan stops.
4. Optional: the Inkbird's cool outlet can close a damper to slow the fire, if your boiler has one.

The Inkbird adds graphs and Wi-Fi control. It is optional: without it, power the VFD from your boiler's existing water thermostat circuit, the same way the original fan was switched.

## Parts

| Part | Budget option | Used in this build | Approx. cost |
|---|---|---|---|
| PID temperature controller | [SOLO Basic SLB4848-C2](https://www.automationdirect.com/adc/shopping/catalog/process_control_-a-_measurement/temperature_-z-_process_controllers/basic_temperature_controllers/slb4848-c2) | SOLO SL9696-CRE (full size, RS-485) | $61 |
| Type-K thermocouple, wide temperature range | [Option 1](https://www.amazon.com/dp/B00OLIOTHM), [option 2](https://www.amazon.com/dp/B09W9W2H5J) | | $10 |
| VFD | [HKS VFD](https://www.amazon.com/HKS-Variable-Frequency-Controller-Converter/dp/B09P31HL9B) (no RS-485) | Huanyang HY01D511B (RS-485, more settings) | $89 |
| Enclosure | [Waterproof enclosure](https://www.amazon.com/TICONN-Waterproof-Electrical-Junction-Enclosure/dp/B0B87TNPRY) | | $79 |
| Water thermostat (optional) | Inkbird ITC-308 Wi-Fi | | |

Larger VFDs may need a larger box. Control panel enclosures come in many sizes.

**Why the upgrades:** the SL9696 and the HY01D511B both have RS-485. That lets a computer or microcontroller read and control them later, for data logging and smart control. AutomationDirect offers free SOLO configuration and monitoring software.

## Wiring

![Wiring schematic](BoilerCommander_wiring/Schematic.png)

KiCad 9 source: [BoilerCommander_wiring/BoilerCommander_wiring.kicad_sch](BoilerCommander_wiring/BoilerCommander_wiring.kicad_sch)

- **Mains:** 110 VAC. A power switch on the bottom of the box switches the controls power.
- **Flue thermocouple:** SOLO terminals 9 (+) and 10 (−).
- **Fan speed signal:** SOLO Output 1 (4–20 mA) goes to the VFD's analog input (AI) and control ground (ACM). Set the VFD to take its speed from the analog input. The schematic notes parameter PD70 for this on the HY series; check your VFD's manual.
- **Run command:** the VFD's FOR terminal is jumpered to DCM, so the fan runs forward whenever the VFD has power.
- **VFD power:** from the thermostat's heat outlet.
- **Thermostat power:** can be fed through a high-limit switch for extra safety. Set the thermostat's high temperature below the limit switch.

Wiring is very similar for almost all VFDs. Configuration options differ slightly between models.

## Safety

- **Mains voltage:** anything at mains voltage must be wired and checked by a qualified electrician, following local electrical code.
- **Boiler safety controls:** keep the boiler's own high-limit and safety controls in place and working. The water thermostat replaces the operating thermostat only, never the high limit.
- **Fan motor:** make sure it is one your VFD is rated to drive. Most VFDs output three-phase power, so check the VFD manual for your motor type.
- **First run:** check the fan and damper behaviour with the boiler in a safe state before leaving it unattended.

## What's next

[Boiler Assistant](https://github.com/Homesteader-Controls/Boiler-Assistant) is the next step: an Arduino-based controller with tank-based burn control, fire-out detection, data logging and a Wi-Fi dashboard. Future Boiler Assistant configurations will be able to drive an RS-485 VFD directly, so the VFD from this build can be reused.

## License

GPL-3.0. See [LICENSE](LICENSE).
