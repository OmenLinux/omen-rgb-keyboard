# HP OMEN RGB Keyboard Driver

<p align="center">
  <img src="assets/logo.svg" alt="OmenLinux" width="600">
</p>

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
> 4. Follow the [troubleshooting steps](TROUBLESHOOTING.md).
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
- **Fan control** - EC-automatic by default, optional CPU and GPU curves (points and the on/off switch persist across reboot), hardware max when a curve asks for it, hysteresis, thermal presets (silent / normal / performance), CPU PL1/PL2, and PPD via `platform_profile` (see [Fan Control](FAN_CONTROL.md))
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
| Omen 16-xf0xxx      | Tested & working  |

## Documentation

- [Usage](USAGE.md) — RGB zones, brightness, mute LED, colors, animations, examples
- [Fan Control](FAN_CONTROL.md) — thermal profiles, power limits, custom fan curves, PPD
- [Omen Key Mapping](KEY_MAPPING.md) — shortcuts, remapping the Omen key, Fn-F4
- [Troubleshooting](TROUBLESHOOTING.md) — module loading, missing zones, Secure Boot

## User-made tools

Community projects built around this driver.

> [!WARNING]
> These tools are community-made scripts and programs, maintained by their authors and not by this project. We do not review or audit them, so we make no claims about their security or safety. Check the code yourself before running anything, and use it at your own risk.

- [omen-tray](https://github.com/Gr33nOpo55um/omen-tray)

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
