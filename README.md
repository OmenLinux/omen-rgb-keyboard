# HP OMEN RGB Keyboard Driver

Linux kernel driver for HP OMEN laptop RGB keyboard lighting. Controls 4-zone RGB lighting with brightness control.

Inspired by the original [hp-omen-linux-module](https://github.com/pelrun/hp-omen-linux-module) by James Churchill (@pelrun).

> [!WARNING]
> ## Support Scope
>
> This project is provided **as-is** and is maintained primarily as a community-developed Linux driver for HP OMEN hardware. It is **not an official HP product or driver**, and the author cannot provide individual support for every laptop model, BIOS version, kernel, distribution, firmware configuration, or third-party software combination.
>
> **Hardware and firmware support is ultimately the responsibility of HP.** HP OMEN laptops are designed and supported by HP, while the Windows-specific firmware interfaces, WMI behavior, and proprietary drivers are outside the control of this project. This driver can only work with the interfaces that HP exposes to Linux.
>
> If an issue is caused by:
> - HP firmware or BIOS behavior
> - missing or broken HP WMI functionality
> - an unsupported or undocumented HP hardware interface
> - HP proprietary Windows drivers or software
> - a particular laptop revision that exposes different hardware/firmware behavior
>
> it may **not be possible for this project to fix it**. In such cases, please report the underlying hardware/firmware compatibility problem to HP as well.
>
> Before opening an issue, please:
> 1. Make sure you are running the latest version of this driver.
> 2. Check whether your exact laptop model is listed under [Supported Hardware](#supported-hardware).
> 3. Check the existing issues for similar reports.
> 4. Follow the troubleshooting steps below.
> 5. Include your kernel version, distribution, laptop model, BIOS version, relevant `dmesg` output, and exact steps to reproduce the problem.
>
> **Issues without sufficient information to reproduce or investigate the problem may be closed without further investigation.**
>
> Please do not open an issue expecting the maintainer to diagnose your entire Linux installation, hardware configuration, or HP firmware. This project is a driver, **not a general Linux or HP support service**.

> [!TIP]
> Need help or want to chat? Join our **official Discord server** for support, questions, or to show off your RGB setups:
> **[➡️ Click here to join Discord](https://discord.gg/8UwyAJ7sBH)**

## Features

- 4-Zone RGB Control - Individual control over each keyboard zone
- All-Zone Control - Set all zones to the same color at once
- Brightness Control - Adjust brightness from 0-100%
- **12 Animation Modes** - Complete animation system with CPU-efficient timer-based updates
- **Omen Key Support** - The Omen key is mapped to KEY_MSDOS for custom shortcuts
- **Fn-F4 Backlight Key** - Handled by the EC firmware on these models, so it works before and after login without any keymap
- **Lighting Survives Resume** - Zone colours and the lighting state are re-applied after suspend and hibernation, where the EC otherwise drops them
- **Mute Button LED Control** - Driven by the kernel's `hda::mute` LED, with a built-in driver path for models missing from the kernel quirk table
- **Fan control** - EC-automatic by default, optional CPU and GPU curves (points and the on/off switch persist across reboot), hardware max when a curve asks for it, hysteresis, thermal presets (silent / normal / performance), CPU PL1/PL2, and PPD via `platform_profile` (see below)
- Real-time Updates - Changes apply immediately
- Hex Color Format - Use standard RGB hex values

## Supported Hardware

- HP OMEN laptops with 4-zone RGB keyboard lighting

| Model Series        | Status            |
|---------------------|-------------------|
| Omen 16-u0000sl     | Tested & working  |
| Omen 16-wf1xxx      | Tested & working  |
| Omen 16-wf0xxx      | Tested & working  |
| Omen 15-dh0025nl    | Tested & working  |
| Omen 15-en1004ns    | Tested & working  |
| Omen 16-wd0xxx      | Tested & working  |
| Omen 14-fb0xxx      | Tested & working  |
| Omen 15-ek0xxx      | Tested & working  |

## Installation

### Prerequisites

```bash
# Arch Linux
sudo pacman -S linux-headers base-devel alsa-lib

# Fedora
sudo dnf install kernel-devel kernel-headers @development-tools dkms alsa-lib-devel

# Ubuntu/Debian
sudo apt install linux-headers-$(uname -r) build-essential libasound2t64
```

**Note**: No userspace ALSA libraries are needed — the mute LED is handled in the kernel. The driver's HDA LED path is compiled out unless built with `OMEN_HDA_LED=y` (see below).

> [!IMPORTANT]
> We've noticed issues when using this driver at the same time with *`hp_wmi`* loaded. Since we implement the same things but in an improved way, there's no reason to keep both fighting each other for WMI events (which **will** cause issues)
> ```bash
> sudo modprobe -r hp_wmi
> echo "blacklist hp_wmi" | sudo tee /etc/modprobe.d/blacklist-hp.conf
> #regenerate your initramfs (dependent on your distro)
> ```

### Build and Install
```bash
# Clone the repository
git clone https://github.com/alessandromrc/omen-rgb-keyboard.git
cd omen-rgb-keyboard

# Build and install
sudo make install
```

The module will be built and installed using DKMS, which will automatically rebuild it on kernel updates.

> [!NOTE]
> If you need to manually interact with DKMS, remember that the DKMS module name uses hyphens (`omen-rgb-keyboard`), while the loaded kernel module uses underscores (`omen_rgb_keyboard`).

### Automatic Loading on Boot
The driver is configured to load automatically on boot. If you need to set this up manually:

```bash
# Create modprobe configuration (for module options)
sudo cp omen_rgb_keyboard.conf /etc/modprobe.d/

# Create systemd module loading configuration
echo "omen_rgb_keyboard" | sudo tee /etc/modules-load.d/omen_rgb_keyboard.conf

# Create state directory (RGB + fan persistence)
sudo mkdir -p /var/lib/omen-rgb-keyboard
```

`install.sh` also makes that directory group-`input` writable and creates the `state` / `fan_state` files. Prefer the script when possible:

```bash
sudo ./install.sh
```

### Non-Root Access (Optional)

By default, controlling the RGB keyboard requires sudo privileges. To allow your user to control the RGB keyboard without sudo:

```bash
# Install udev rules and configure user permissions
sudo ./install-udev-rules.sh
```

This script will:
- Install udev rules that grant access to users in the 'input' group
- Add your user to the 'input' group automatically
- Reload udev rules to apply changes immediately

**Important:** After running this script, you need to log out and log back in (or run `newgrp input`) for the group membership to take effect.

After installation, you can control the keyboard without sudo:
```bash
# No sudo needed!
echo "rainbow" | tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_mode
echo "5" | tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_speed
```

## Usage

### Loading the Module
```bash
# Load the module
sudo modprobe omen_rgb_keyboard

# Check if it loaded successfully
lsmod | grep omen_rgb_keyboard
```

### Controlling RGB Lighting

The driver creates sysfs attributes in `/sys/devices/platform/omen-rgb-keyboard/rgb_zones/`:

#### Individual Zone Control
```bash
# Set zone 0 to red
echo "FF0000" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/zone00

# Set zone 1 to green
echo "00FF00" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/zone01

# Set zone 2 to blue
echo "0000FF" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/zone02

# Set zone 3 to purple
echo "FF00FF" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/zone03
```

#### All-Zone Control
```bash
# Set all zones to the same color
echo "FFFFFF" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/all
```

#### Brightness Control
```bash
# Set brightness to 50%
echo "50" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/brightness

# Set brightness to 100% (maximum)
echo "100" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/brightness

# Turn off lighting (0% brightness)
echo "0" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/brightness
```

#### Mute Button LED Control

The mute button LED is usually driven by the **kernel**: the in-tree Realtek fixups 
(kernel bugzilla #214735) register an `hda::mute` LED class device backed by the 
codec coefficient and let `snd_ctl_led` follow the
mixer switch.

```bash
# Current state and binding
cat /sys/class/leds/hda::mute/brightness
cat /sys/class/leds/hda::mute/trigger      # should show [audio-mute]

# Which controls the LED follows
cat /sys/class/sound/ctl-led/speaker/mode
cat /sys/class/sound/ctl-led/mic/mode
```

Because the LED is bound to the internal codec, it follows the internal
speaker/headphone mute and stays put when the default sink is Bluetooth, USB or
HDMI. That is the kernel's behaviour, not a driver bug.

**When the kernel does not cover your model.** Some newer OMEN boards are
missing from the kernel's Realtek quirk table, so no `hda::mute` appears and the
indicator stays dark. The driver carries its own HDA LED code for exactly these
machines. It is built in by default and runs whenever the kernel does not
expose `hda::mute`. `make reinstall` / a plain `modprobe` is enough; pass
`mute_led=0` to force the path off.

`install.sh` still installs the userspace monitor when `/sys/class/leds/hda::mute`
is missing. If the kernel LED exists, it leaves the monitor alone.
`OMEN_INSTALL_MUTE_MONITOR=0` / `=1` override that decision.

Manual setup:

```bash
# Drop the code from the module entirely (not needed on most machines)
make -C src OMEN_HDA_LED=n

# Force the driver-side path off (kernel already drives the LED, or unused)
sudo modprobe omen_rgb_keyboard mute_led=0
```

`mute_led` can also go into `/etc/modprobe.d/omen_rgb_keyboard.conf` or the
kernel command line (`omen_rgb_keyboard.mute_led=0`). It is ignored whenever
the kernel already exposes `hda::mute`, because two writers would race on the
same codec coefficient.

The driver does not poll ALSA, so the path needs the userspace monitor to follow
the sound server. With it active, these files exist:

```bash
# Turn the LED on/off directly
echo 1 | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/mute_led
echo 0 | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/mute_led

# Push state from userspace (PipeWire/Bluetooth)
echo 1 | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/mute_state
echo 0 | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/mute_state
```

The `omen-mute-monitor` user service polls `wpctl` every 100 ms and writes
`mute_state`; `install.sh` installs and enables it unless the kernel LED is
present or `OMEN_INSTALL_MUTE_MONITOR=0` is set.

**If `hda::mute` does not exist.** That means your subsystem ID is missing from
the kernel's Realtek quirk table, so nothing in the kernel drives the LED: the
mute key and software mute work, the indicator does not. This is what
[issue #3](https://github.com/OmenLinux/omen-rgb-keyboard/issues/3) reported on
an OMEN 16-wf0xxx (`103c:8bab`, ALC245 behind SOF).

Check what the kernel sees:

```bash
ls /sys/class/leds/ | grep hda          # empty => no kernel LED, driver path needed
cat /proc/asound/cards                  # codec card, e.g. 1 [sof-hda-dsp]
grep -i codec /proc/asound/card*/codec* # Codec: Realtek ALC245
cat /sys/class/dmi/id/board_name        # subsystem id, e.g. 8787
```

If the codec LED verb works, the hardware is fine and only the quirk is missing.
For ALC245 that is index `0x0B` on NID `0x20` (card/device from the line above):

```bash
sudo hda-verb /dev/snd/hwC1D0 0x20 0x500 0x0B
sudo hda-verb /dev/snd/hwC1D0 0x20 0x400 0x7778   # LED on
sudo hda-verb /dev/snd/hwC1D0 0x20 0x400 0x7774   # LED off
```

If the LED reacts, the long-term fix is a one-line
`SND_PCI_QUIRK(0x103c, 0x<board>, ..., ALC245_FIXUP_HP_MUTE_LED_COEFBIT)` in
`sound/pci/hda/patch_realtek.c`, the same way
[bug #214735](https://bugzilla.kernel.org/show_bug.cgi?id=214735) was fixed for
other models — send it upstream. Until then the driver path above covers it, and
it steps aside automatically once the kernel quirk lands.


#### Reading Current Values
```bash
# Check current brightness
cat /sys/devices/platform/omen-rgb-keyboard/rgb_zones/brightness

# Check current animation mode
cat /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_mode

# Check current animation speed
cat /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_speed

# Check current zone colors
cat /sys/devices/platform/omen-rgb-keyboard/rgb_zones/zone00
cat /sys/devices/platform/omen-rgb-keyboard/rgb_zones/zone01
# etc...
```

### Fan control (`/sys/devices/platform/omen-rgb-keyboard/fan/`)

Requires the same HP WMI GUID as RGB; **blacklist `hp_wmi`** if both would load (see above). Custom fan curves need Victus-S WMI, a valid BIOS fan table, and **`CONFIG_THERMAL`** so a thermal zone can be read. **`max_fan` works on all supported fan interfaces.** On boards that only expose classic WMI, writing custom points to `fan_curve` or `gpu_fan_curve`, and `fan_curve_enable=1`, fail with **`EOPNOTSUPP`**; `default`/`ec` (and `cpu`/`default` for the GPU curve) still work and remain the way to clear a saved curve.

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

While `thermal_profile` is `performance`, AC plug/unplug re-sends PL1/PL2 defaults so the EC picks the correct wattage for the new power source (same fix as mainline `hp-wmi`).

The PL1/PL2 "default" request (`0 0`) is only sent on the boards where mainline `hp-wmi` sends it (the Victus-S path; list in `src/fan/omen_fan.c`). Other firmware can apply `0 0` literally and set the CPU package limits to 0 W, which throttles the CPU and iGPU (seen on OMEN Transcend 14, board 8C58). On those boards explicit `PL1 PL2` values still work.

```bash
F=/sys/devices/platform/omen-rgb-keyboard/fan
echo performance | tee "$F/thermal_profile"
echo "65 65" | tee "$F/power_limits"   # custom PL1/PL2 (watts)
echo default | tee "$F/power_limits"    # back to BIOS defaults (supported boards only)
```

#### Power Profiles Daemon (PPD)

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

#### Fan curve format

Curves are **space-separated** pairs:

**`temperature_C:fan_percent`**

- **Temperature:** degrees Celsius from the selected thermal zone (typically CPU package).
- **Fan percent:** `0`–`100`. `0` is zero-RPM. `1`–`99` scale linearly in RPM up to the measured hardware max. `100` (or the word `max`) is that max. A value above 100 is read as an RPM and stored as the matching percent, so existing percent curves keep working and read back the same way.

You need **at least 2** points and may use **up to 8** points per curve. Order does not matter; the driver sorts by temperature. Between two adjacent points the driver **linearly interpolates** fan percent vs temperature; below the lowest point it clamps to that point’s percent, and above the highest it clamps to the last point’s percent.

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

### Color Format

Colors are specified in RGB hex format:
- `FF0000` = Red
- `00FF00` = Green
- `0000FF` = Blue
- `FFFFFF` = White
- `000000` = Black (off)

### Brightness Range

Brightness is specified as a percentage (0-100):
- `0` = Completely off
- `50` = 50% brightness
- `100` = Maximum brightness

### Preventing the Desktop From Dimming the Keyboard

Desktop environments dim the keyboard backlight when the session goes idle by
writing to the `omen::kbd_backlight` LED class device. GNOME fades it to
`idle-brightness` and back, on battery and on AC alike.

`brightness_lock` makes the driver ignore brightness changes arriving that way:

```bash
# Ignore them from now on
echo 1 | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/brightness_lock

# Back to normal
echo 0 | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/brightness_lock
```

To have it apply from boot, set the module parameter in
`/etc/modprobe.d/omen_rgb_keyboard.conf`:

```
options omen_rgb_keyboard brightness_lock=1
```

While it is set, the desktop's own keyboard-backlight control no longer has any
effect, since the driver cannot tell an idle fade from a deliberate change. Set
the level directly instead:

```bash
echo 80 | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/brightness
```

Enabling the lock while the backlight happens to be off raises it to full
first, because a locked level of zero could not be undone from the desktop:
the lock is exactly what stops the desktop touching the backlight.

### Keyboard Backlight On Boot

The EC keeps the keyboard lighting power separate from the zone colours, so
writing colours alone does not light a keyboard whose backlight was left off.
The driver switches that power on when it loads, as long as the saved
brightness is not zero.

`lighting` reads the hardware state and switches it directly:

```bash
# Read 1 (on) or 0 (off)
cat /sys/devices/platform/omen-rgb-keyboard/rgb_zones/lighting

# Switch the backlight on / off
echo 1 | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/lighting
echo 0 | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/lighting
```

To keep the keyboard dark at boot, disable the automatic switch-on in
`/etc/modprobe.d/omen_rgb_keyboard.conf`:

```
options omen_rgb_keyboard lighting_on_boot=0
```

### Animation Modes

The driver supports 12 different animation modes:

**Basic Modes:**
- **static** - No animation, static colors (default)
- **breathing** - Smooth breathing effect that fades in and out
- **rainbow** - Rainbow wave that cycles through all colors
- **wave** - Wave effect that moves across the zones
- **pulse** - Pulsing effect with varying intensity

**Advanced Modes:**
- **chase** - Lights follow each other in sequence across zones
- **sparkle** - Random sparkle effect with bright white flashes
- **candle** - Warm flickering candle effect with orange/red colors
- **aurora** - Aurora borealis effect with flowing green/blue waves
- **disco** - Disco strobe effect with bright multi-colored flashes
- **gradient** - Custom color cycling with per-zone-group configuration
- **spectrum** - Slow, even hue cycle with the whole keyboard in unison (20s at speed 1)

### Animation Speed

Animation speed is controlled by a value from 1-10:
- `1` = Slowest animation
- `5` = Default speed
- `10` = Fastest animation

## Examples

### Gaming Setup
```bash
# Red gaming theme
echo "FF0000" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/all
echo "75" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/brightness
```

### Rainbow Effect
```bash
echo "FF0000" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/zone00  # Red
echo "FF8000" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/zone01  # Orange
echo "FFFF00" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/zone02  # Yellow
echo "00FF00" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/zone03  # Green
```

### Subtle White Lighting
```bash
echo "FFFFFF" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/all
echo "25" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/brightness
```

### Animation Examples
```bash
# Breathing red effect
echo "FF0000" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/all
echo "breathing" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_mode
echo "3" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_speed

# Rainbow wave
echo "rainbow" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_mode
echo "5" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_speed

# Chase effect
echo "00FF00" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/all
echo "chase" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_mode
echo "4" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_speed

# Sparkle effect
echo "FFFFFF" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/all
echo "sparkle" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_mode
echo "2" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_speed

# Aurora effect (uses its own colors)
echo "aurora" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_mode
echo "3" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_speed

# Disco strobe effect
echo "disco" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_mode
echo "6" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_speed

# Candle effect (uses its own warm colors)
echo "candle" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_mode
echo "4" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_speed

# Spectrum cycle (uses its own colors, slowest speed gives a 20 second cycle)
echo "spectrum" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_mode
echo "1" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_speed
```

### Gradient Animation
```bash
# Configure gradient: zones 0,1,2 cycle red→green→blue, zone 3 cycles purple→orange
echo "0,1,2:FF0000,00FF00,0000FF;3:800080,FFA500" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/gradient_config

# Start gradient animation at speed 5
echo "gradient" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_mode
echo "5" | sudo tee /sys/devices/platform/omen-rgb-keyboard/rgb_zones/animation_speed
```

## Tray App

`tools/omen-tray` is a small system tray app (Python + PyQt6) for the lighting:
per-zone colour pickers, brightness, animation mode and speed. The tray icon
shows the current zone colours; left-click opens the settings window,
right-click gives quick presets.

```bash
# PyQt6: python-pyqt6 (Arch), python3-pyqt6 (Fedora/Debian)
./tools/omen-tray/install.sh --autostart   # installs to ~/.local, starts at login
./tools/omen-tray/install.sh --uninstall
```

It writes the same `rgb_zones/` files as the shell examples above, so it needs
the udev rule (`install-udev-rules.sh`) and your user in the `input` group.
Gradient groups are not editable in the app yet; set them via `gradient_config`.

## Omen Key Mapping

The driver intercepts the Omen key press and maps it to `KEY_MSDOS`, allowing you to bind custom shortcuts to it.

Fn-F12 (the Windows key lock, the padlock next to the Windows logo) is reported separately as `KEY_PROG1` (`XF86Launch1`). The two keys arrive as different WMI events, but both used to end up as `KEY_MSDOS`, so a shortcut bound to the Omen key also fired on Fn-F12. The keymap now is:

| Key | WMI event | Scancode | Reports |
|-----|-----------|----------|---------|
| Omen | `0x1d` | `0x21a5` | `KEY_MSDOS` |
| Fn-F12 lock on | `0x4` | `0x21a4` | `KEY_PROG1` |
| Fn-F12 lock off | `0x4` | `0x121a4` | `KEY_PROG1` |

The firmware locks the Windows key itself; the driver only exposes the event. An empty payload is resolved through the firmware hotkey query, so the Omen key on models that send it with no payload (OMEN 15-dh0xxx) still reports `KEY_MSDOS`.

### Setting Up Shortcuts

**GNOME:**
1. Open Settings → Keyboard → Keyboard Shortcuts
2. Click "+" to add a custom shortcut
3. Press the Omen key when prompted
4. Assign your desired action

**KDE Plasma:**
1. System Settings → Shortcuts → Custom Shortcuts
2. Edit → New → Global Shortcut → Command/URL
3. Set the trigger to the Omen key
4. Assign your command

**i3/Sway:**
Add to your config file:
```
bindsym XF86DOS exec your-command-here
```

### Customizing the Key Mapping

If you want to map the Omen key to a different key, edit `src/wmi/omen_wmi.c`:

```c
static const struct key_entry hp_wmi_keymap[] = {
    { KE_KEY, OMEN_KEY_SCANCODE, { KEY_MSDOS } },  // Change KEY_MSDOS to your preferred key
    { KE_END, 0 }
};
```

After changing, rebuild with `sudo make install`.

## Lighting After Suspend and Hibernation

The EC drops the zone colours and the lighting bit across suspend, hibernation and an AC plug while the machine sleeps. On wakeup the driver re-sends the stored colours and power state from `.resume`/`.restore`, so the keyboard comes back as the user left it.

Desktops fade the backlight to zero before sleeping and do not always raise it again, which would repaint the keyboard black. The driver therefore remembers the last level the keyboard was actually lit at and restores that one when it finds a zero left over; a zero written through `rgb_zones/brightness` counts as a deliberate "dark keyboard" and is kept.

A keyboard that still comes back dark after this is a bug worth reporting with `dmesg | grep omen_rgb_keyboard` output.

## Fn-F4 Backlight Key

On these models `Fn-F4` is handled entirely by the EC firmware: the lighting is switched on and off before the OS sees anything, and the press is not forwarded as a key event. That is why the key works on the lock screen and inside a session without any keymap, and why no hwdb entry or input handler is shipped for it.

## Troubleshooting

### Module Not Loading
```bash
# Check if WMI is supported
sudo dmesg | grep -i wmi

# Check for errors
sudo dmesg | grep -i omen_rgb_keyboard
```

### No RGB Zones Found
```bash
# Verify the module loaded
lsmod | grep omen_rgb_keyboard

# Check sysfs path
ls -la /sys/devices/platform/omen-rgb-keyboard/rgb_zones/
```

### Colors Not Changing
- Ensure you're using the correct hex format (6 characters, uppercase)
- Check that brightness is not set to 0
- Verify the module loaded without errors

### Secure Boot (Key was rejected by service)
If your Linux distribution enforces strict Secure Boot policies, the kernel will block unsigned drivers from loading, throwing an error like: `modprobe: ERROR: could not insert 'omen_rgb_keyboard': Key was rejected by service`.

To resolve this, you must sign the kernel module using a trusted Machine Owner Key (MOK) so your UEFI firmware allows it to load.

* **If you already have existing keys** (you may already have a MOK/key pair, common if you previously set up Secure Boot module signing, e.g. for NVIDIA drivers): Configure DKMS to use your existing private key and public certificate before running `dkms install`.
* **If you do not have a MOK**: You will need to generate a key pair, enroll it in your firmware via `mokutil`, and script DKMS to use it.

For instructions and automated scripts to handle MOK generation and DKMS signing, see the [Community DKMS Signing Guide](https://gist.github.com/sbueringer/bd8cec239c44d66967cf307d808f10c4) or the [Arch Wiki DKMS Documentation](https://wiki.archlinux.org/title/Dynamic_Kernel_Module_Support#Secure_Boot).



## Technical Details

- Driver Name: `omen-rgb-keyboard`
- WMI Interface: Uses HP's native WMI commands for maximum compatibility
- Buffer Layout: Matches HP's Windows implementation exactly
- Animation System: CPU-efficient timer-based updates with 20 FPS
- State Persistence: RGB/animation → `/var/lib/omen-rgb-keyboard/state`; fan mode/curves → `/var/lib/omen-rgb-keyboard/fan_state`
- Kernel Compatibility: Linux 5.0+

## License

GPL-3.0

## Contributing

Feel free to submit issues and pull requests.

## Disclaimer

This driver is provided as-is, use at your own risk. The author is not responsible for any damage to your hardware.
