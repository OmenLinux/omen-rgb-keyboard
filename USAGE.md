# Usage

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

For fan control (`/sys/devices/platform/omen-rgb-keyboard/fan/`), see
[Fan Control](FAN_CONTROL.md).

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

## Lighting After Suspend and Hibernation

The EC drops the zone colours and the lighting bit across suspend, hibernation and an AC plug while the machine sleeps. On wakeup the driver re-sends the stored colours and power state from `.resume`/`.restore`, so the keyboard comes back as the user left it.

Desktops fade the backlight to zero before sleeping and do not always raise it again, which would repaint the keyboard black. The driver therefore remembers the last level the keyboard was actually lit at and restores that one when it finds a zero left over; a zero written through `rgb_zones/brightness` counts as a deliberate "dark keyboard" and is kept.

A keyboard that still comes back dark after this is a bug worth reporting with `dmesg | grep omen_rgb_keyboard` output.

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
