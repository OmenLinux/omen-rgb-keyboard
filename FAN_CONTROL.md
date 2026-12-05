# Fan Control

### Fan control (`/sys/devices/platform/omen-rgb-keyboard/fan/`)

Requires the same HP WMI GUID as RGB; **blacklist `hp_wmi`** if both would load (see the main [README](README.md)). Custom fan curves need Victus-S WMI, a valid BIOS fan table, and **`CONFIG_THERMAL`** so a thermal zone can be read. **`max_fan` works on all supported fan interfaces.** On boards that only expose classic WMI, writing custom points to `fan_curve` or `gpu_fan_curve`, and `fan_curve_enable=1`, fail with **`EOPNOTSUPP`**; `default`/`ec` (and `cpu`/`default` for the GPU curve) still work and remain the way to clear a saved curve.

By default the **EC owns the fans** (automatic). `fan_curve` shows the reference table for the active thermal preset until you save your own points. Writing `fan_curve` turns the custom-speed switch on and overrides the EC. The points and that switch are stored in `/var/lib/omen-rgb-keyboard/fan_state` and come back the same way after reboot. With the switch off, the points stay saved and the EC runs the fans.

| File | Purpose |
|------|---------|
| `cpu_fan_rpm`, `gpu_fan_rpm` | Read-only RPM (where supported) |
| `max_rpm` | CPU and GPU maximum RPM. The driver measures this the first time it loads, stores it with the animation state, and only reads it after that |
| `max_fan` | `0` / `1` — max fans off/on (always available). Manual `1` is sticky until you write `0` |
| `thermal_profile` | Write `silent`, `normal`, or `performance` (WMI preset). Also applies GPU CTGP/PPAB and, on supported boards (see below), re-actualizes PL1/PL2 defaults. Leaves a saved custom curve and the custom-speed switch alone. With no saved custom, the built-in curve for that preset is shown and applied |
| `power_limits` | CPU PL1/PL2 in watts (`PL1 PL2`), or `default` / `0 0` to restore BIOS defaults (supported boards only; elsewhere this returns `EOPNOTSUPP`). PL2 must be ≥ PL1. Read shows last written values (firmware has no get) |
| `fan_curve` | CPU curve. Read points as `temp:percent`. Write pairs to save a custom curve and turn the switch on (returns `EOPNOTSUPP` where curves are not supported). Write `default` or `ec` to return **both** fans to the EC (points kept, switch off). Until a GPU curve is set, this curve also drives the GPU fan |
| `gpu_fan_curve` | GPU curve, same format. Saving one does not turn the switch on by itself (returns `EOPNOTSUPP` where curves are not supported). Write `cpu` or `default` to follow `fan_curve` again. Read shows `(cpu)` while it is following |
| `fan_curve_enable` | `0` returns both fans to the EC and keeps the saved points. `1` drives the saved CPU curve, and the GPU curve too if one is saved; on interfaces without curve support it fails with `EOPNOTSUPP`. This switch is restored after reboot |
| `fan_temp_zone` | Thermal zone for the CPU curve (e.g. `x86_pkg_temp`). If unset, the driver tries common zone names |
| `gpu_fan_temp_zone` | Thermal zone for the GPU curve. Empty means the CPU zone, including when the laptop has no separate GPU sensor |

**hwmon / TLP:** the driver also registers a fan hwmon chip named `omen_fan` under `/sys/class/hwmon/hwmon*/` (`fan1_input` = CPU, `fan2_input` = GPU). `sensors` and `tlp-stat -t` read those, so fan speed shows up there alongside the temperatures; the values come from the same tach as `cpu_fan_rpm`/`gpu_fan_rpm`.

**Hysteresis:** while a curve is applied, fan percent uses a 3°C band so speeds do not chatter around a setpoint. WMI speed is only rewritten when the mapped speed byte changes. The curve worker only runs when it has something to drive — an active curve or an automatic max-fan request — so a `performance` preset alone does not start temperature polling.

**Max RPM:** the first time the driver loads with no stored measurement, it runs the fans at hardware max, reads the tach, and saves that CPU/GPU pair the same way animation settings are saved (`/var/lib/omen-rgb-keyboard/max_rpm`). On boards where that tach stays at 0 while max fan is held, the driver reads it again just after releasing max, and retries later in boot if the tach was not ready yet. `fan/max_rpm` shows those numbers. Every later load uses the stored value and does not measure again. Each curve's percent is a straight ramp up to that fan's max. **100** (or `max`) on a curve is that hardware max. The max-fan command spins both fans, so it is used only when every fan the driver is controlling asks for 100. A single fan at 100 gets the top manual speed for that fan. It releases when the curve drops below 100 (the 3°C band still applies). A manual `max_fan=1` is never cleared by this path.

**No temperature:** if the driver cannot read the CPU temperature (no `k10temp` and no matching thermal zone), it does not guess. It leaves the fans to the EC and logs `no CPU temperature`, and the curve takes over again once a reading works.

**Fan speed 0 (`fan_speed0_auto`):** on most Victus-S boards, fan speed 0 means "EC automatic", and the driver sends it to hand the fans back. Some ECs take 0 as a literal stop instead, which leaves both fans at 0 RPM (board 8E35, OMEN 16-ap0xxx; see issues #27 and #28). On those boards the driver never sends 0. It returns the fans to the EC by re-applying the current thermal profile, and curve percent 0 maps to the lowest speed in the BIOS fan table. The load log says which mode is active (`fan speed 0 is ...`). If your fans stop when you clear `max_fan`, write `fan_curve_enable=0`, or after the first-load max RPM probe, set this parameter and please report your board name (`cat /sys/class/dmi/id/board_name`):

```
# /etc/modprobe.d/omen_rgb_keyboard.conf
options omen_rgb_keyboard fan_speed0_auto=0   # 0 = speed 0 stops the fans here, 1 = speed 0 is automatic, -1 = detect (default)
```

While `thermal_profile` is `performance`, AC plug/unplug re-sends PL1/PL2 defaults so the EC picks the correct wattage for the new power source (same fix as mainline `hp-wmi`).

The PL1/PL2 "default" request (`0 0`) is only sent on the boards where mainline `hp-wmi` sends it (the Victus-S path; list in `src/fan/omen_fan.c`). Other firmware can apply `0 0` literally and set the CPU package limits to 0 W, which throttles the CPU and iGPU (seen on OMEN Transcend 14, board 8C58). On those boards explicit `PL1 PL2` values still work.

```bash
F=/sys/devices/platform/omen-rgb-keyboard/fan
echo performance | tee "$F/thermal_profile"
echo "65 65" | tee "$F/power_limits"   # custom PL1/PL2 (watts)
echo default | tee "$F/power_limits"    # back to BIOS defaults (supported boards only)
```

### Power Profiles Daemon (PPD)

The driver registers an ACPI `platform_profile` handler (same interface mainline `hp-wmi` uses), so **power-profiles-daemon**, GNOME/KDE power controls, and `powerprofilesctl` drive the Omen thermal modes:

| PPD profile | Kernel `platform_profile` | Driver thermal mode |
|-------------|---------------------------|---------------------|
| `power-saver` | `low-power` | `silent` |
| `balanced` | `balanced` | `normal` |
| `performance` | `performance` | `performance` |

```bash
# Via PPD (D-Bus / desktop UI)
powerprofilesctl set performance

# Or directly via the kernel ABI PPD watches
echo performance | sudo tee /sys/firmware/acpi/platform_profile
cat /sys/firmware/acpi/platform_profile_choices
```

Writing `fan/thermal_profile` keeps PPD in sync (and the reverse). Keep `hp_wmi` blacklisted so only this handler owns the profile.

With udev rules installed, users in the `input` group can use `tee` on these files without `sudo`, same as RGB.

### Fan curve format

Curves are **space-separated** pairs:

**`temperature_C:fan_percent`**

- **Temperature:** degrees Celsius from the selected thermal zone (typically CPU package).
- **Fan percent:** `0`–`100`. `0` is zero-RPM. `1`–`99` scale linearly in RPM up to the measured hardware max. `100` (or the word `max`) is that max. A value above 100 is read as an RPM and stored as the matching percent, so existing percent curves keep working and read back the same way.

You need **at least 2** points and may use **up to 8** points per curve. Order does not matter; the driver sorts by temperature. Between two adjacent points the driver **linearly interpolates** fan percent vs temperature; below the lowest point it clamps to that point's percent, and above the highest it clamps to the last point's percent.

```bash
F=/sys/devices/platform/omen-rgb-keyboard/fan

# Same format as before. 100 at 92°C is the measured max RPM.
echo "45:0 60:40 75:70 92:100" | tee "$F/fan_curve"

# Or name the RPM; it is saved as a percent of that fan's learned max.
echo "45:0 60:2400 75:3600 92:max" | tee "$F/fan_curve"

# GPU fan on its own curve. CPU curve is unchanged.
echo "40:0 70:3000 90:max" | tee "$F/gpu_fan_curve"
# GPU follows the CPU curve again
echo cpu | tee "$F/gpu_fan_curve"

# Hand both fans back to the EC — custom points stay
echo 0 | tee "$F/fan_curve_enable"
# or: echo default | tee "$F/fan_curve"

# Re-apply the saved custom curve later
echo 1 | tee "$F/fan_curve_enable"
```

Until you write custom points, `fan_curve` shows the built-in silent / normal / performance curve for the active `thermal_profile` (five points each, still in percent). Switching profile updates that curve only when you have **not** saved a custom one. Saved points are kept across profile changes, restore-to-EC, and reboot. The on/off switch is kept too: if it was on, both curves drive again after boot; if it was off, the EC runs the fans and the points are still there when you turn it back on.
