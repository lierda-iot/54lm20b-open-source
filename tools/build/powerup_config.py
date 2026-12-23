"""Compile the nPM PowerUP v2 charger export for the CY572829 pack, no third-party deps."""
import json
import math
from decimal import Decimal
from pathlib import Path


def generate(data, *, preserve_vbus=False, typec=False):
    if data["deviceType"] != "npm1300" or data["fileFormatVersion"] != 2:
        raise ValueError("Expected an nPM1300 PowerUP v2 configuration")
    c = data["charger"]

    def integer(value, name):
        if isinstance(value, bool) or not isinstance(value, (int, Decimal)) or value != int(value):
            raise ValueError(f"Invalid {name}")
        return int(value)

    def scaled(value, name):
        return integer(Decimal(str(value)) * 1000, name)

    # The offline enable toggle and discharge limit are deliberately not imported.
    # Boot enable is gated by the application. Preserve the board's discharge range.
    if c["enableVBatLow"] is not False or c["enableRecharging"] is not True:
        raise ValueError("Require low-voltage charging off and automatic recharge on")
    beta = integer(c["ntcBeta"], "ntcBeta")
    if c["ntcThermistor"] != "10 kΩ" or beta != 3435:
        raise ValueError("CY572829 and the BLE decoder require a 10 kOhm, B3435 NTC")
    vterm = scaled(c["vTerm"], "vTerm")
    warm = scaled(c["vTermR"], "vTermR")
    current = integer(c["iChg"], "iChg")
    iterm = integer(c["iTerm"], "iTerm")
    vbus = 0 if preserve_vbus else scaled(data["usbPower"]["currentLimiter"], "USB input limit")
    if not (4000 <= warm <= min(4100, vterm) and vterm <= 4350 and not (vterm % 50 or warm % 50)):
        raise ValueError("Invalid CY572829 termination voltages")
    if current not in (100, 140, 200, 350) or iterm not in (10, 20):
        raise ValueError("Unsupported ICHG or ITERM")
    allowed = (100, 500, 1500) if typec else (100, 500)
    if not preserve_vbus and vbus not in allowed:
        raise ValueError(f"Expected USB input limit in {allowed} mA")
    if scaled(c["vTrickleFast"], "vTrickleFast") != 2900:
        raise ValueError("Expected 2.9 V trickle threshold")

    temps = [integer(c[k], k) for k in ("tCold", "tCool", "tWarm", "tHot")]
    cold, cool, warm_temp, hot = temps
    if not 0 <= cold < cool < warm_temp < hot <= 43:
        raise ValueError("Invalid CY572829 JEITA limits")
    # Equal NTC and bias resistances at 25 C. Round stop boundaries inward.
    def adc(t):
        return 1024 / (1 + math.exp(beta * (1 / 298.15 - 1 / (273.15 + t))))

    stop, resume = (integer(c[k], k) for k in ("tChgStop", "tChgResume"))
    if not 0 < resume < stop <= 110:
        raise ValueError("Invalid die temperature limits")
    # Same conversion as the NCS npm13xx charger driver.
    def die(t):
        return round((394670 - t * 1000) * 5 / 3963)

    values = {
        "VBUS_MA": min(vbus, 500), "DEFAULT_MA": current, "ITERM_PERCENT": iterm,
        "VTERM_MV": vterm, "WARM_MV": warm,
        "COLD_ADC": math.floor(adc(cold)), "COOL_ADC": math.floor(adc(cool)),
        "WARM_ADC": math.ceil(adc(warm_temp)), "HOT_ADC": math.ceil(adc(hot)),
        "DIE_STOP_ADC": die(stop), "DIE_RESUME_ADC": die(resume),
    }
    # The shared charger writes VBUS_MA to both startup and runtime registers.
    # Only an application monitoring CC may raise the runtime limit.
    if typec:
        values["TYPEC_MAX_MA"] = vbus
    return ("/* Generated from PowerUP JSON. Do not edit. */\n#pragma once\n"
            + "".join(f"#define PROFILE_{k} {v}\n" for k, v in values.items()))


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("dest", type=Path)
    usb = parser.add_mutually_exclusive_group()
    usb.add_argument("--preserve-vbus", action="store_true")
    usb.add_argument("--typec", action="store_true", help="Separate CC-qualified runtime limit")
    args = parser.parse_args()
    source, dest = args.source, args.dest
    config = json.loads(source.read_text(encoding="utf-8-sig"), parse_float=Decimal)
    output = generate(config, preserve_vbus=args.preserve_vbus, typec=args.typec)
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_text(output, encoding="ascii")
