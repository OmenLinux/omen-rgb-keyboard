// SPDX-License-Identifier: GPL-3
/*
 * HP OMEN FourZone RGB Keyboard Driver - Main Module
 *
 * A clean, lightweight Linux kernel driver for HP OMEN laptop RGB keyboard lighting.
 * Provides full control over 4-zone RGB lighting with brightness control.
 *
 * Author: alessandromrc
 * Based on reverse engineering of HP's Windows WMI interface
 */

#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/wmi.h>
#include <linux/pm.h>
#include <generated/utsrelease.h>

#include "omen_rgb_keyboard.h"
#include "omen_wmi.h"
#include "omen_fan.h"
#include "omen_zones.h"
#include "omen_animations.h"
#include "omen_state.h"
#include "omen_hda_led.h"

MODULE_AUTHOR("alessandromrc");
MODULE_DESCRIPTION(DRIVER_DESC);
MODULE_VERSION(DRIVER_VERSION);
MODULE_LICENSE("GPL");
MODULE_SOFTDEP("pre: platform_profile");

static struct platform_device *hp_wmi_platform_dev;

static int __init hp_wmi_bios_setup(struct platform_device *device)
{
	int ret;
	
	/* Initialize animation system */
	animation_init();
	
	/*
	 * Setup zones and create sysfs attributes. This seeds original_colors
	 * from a hardware read, so it has to run before the saved state is
	 * loaded rather than after, or it overwrites what was restored and the
	 * saved colors never take effect.
	 */
	ret = fourzone_setup(device);
	if (ret) {
		animation_cleanup();
		return ret;
	}

	/* Load saved state */
	load_animation_state();

	/*
	 * A saved level of zero plus brightness_lock=1 from modprobe.d would
	 * otherwise come up dark with nothing able to raise it.
	 */
	fourzone_apply_brightness_lock();

	/*
	 * Register the LED classdev with the brightness the driver is actually
	 * using. Left at the default 0 it reports the backlight as off, so
	 * desktop keyboard-backlight controls show it off and the keyboard
	 * stays dark until the user moves that control.
	 */
	omen_kbd_led.brightness = global_brightness;
	ret = devm_led_classdev_register(&device->dev, &omen_kbd_led);
	if (ret)
		pr_warn("Failed to register keyboard LED classdev: %d\n", ret);

	ret = omen_fan_setup(device);
	if (ret)
		pr_warn("Fan control sysfs unavailable: %d\n", ret);

	/* Setup input device for Omen key handling */
	ret = hp_wmi_input_setup();
	if (ret) {
		pr_warn("Failed to setup input device: %d\n", ret);
	}

	/* HDA LED control for machines the kernel does not cover */
	ret = omen_hda_led_init();
	if (ret)
		pr_warn("Failed to initialize HDA LED control: %d\n", ret);
	
	/*
	 * Push the restored state to the hardware. An animation does this on
	 * its first tick, but static mode wrote nothing at all, leaving the
	 * keyboard on whatever the firmware had until something changed.
	 */
	if (animation_get_mode() != ANIMATION_STATIC) {
		animation_start();
	} else {
		fourzone_apply_current_colors();
	}

	fourzone_lighting_on_boot();

	return 0;
}

/*
 * The EC forgets the zone colours and the lighting power state across S3, S4
 * and an AC plug while the machine sleeps, while this driver keeps both in
 * memory. Without a resume path the keyboard came back dark and only a manual
 * write to rgb_zones brought it back. .restore covers a hibernation image,
 * .resume the ordinary suspend-to-RAM wakeup.
 *
 * The lighting bit is captured on the way out, not read back on the way in:
 * Fn-F4 is handled by the EC firmware, so the bit is the only record of what
 * the user chose, and it is gone by the time the machine wakes up.
 */
static bool suspend_in_progress;

static int omen_rgb_suspend(struct device *dev)
{
	omen_capture_lighting();
	suspend_in_progress = true;
	return 0;
}

static int omen_rgb_resume(struct device *dev)
{
	pr_info("Restoring keyboard lighting after system resume\n");
	suspend_in_progress = false;
	omen_restore_lighting();
	return 0;
}

/*
 * A sleep attempt that never enters S3 returns through .freeze/.thaw pair
 * without .suspend/.resume: the EC has already dropped the lighting bit and
 * the zone colours, and nothing restored them, which left the keyboard dark
 * until the next full cycle. Thaw runs only after a freeze that got far
 * enough for the EC to be touched, so restoring unconditionally there is
 * safe. The flag keeps a resume that follows a completed sleep from
 * re-capturing, or the resume-time read would record the EC's reset "off".
 */
static int omen_rgb_freeze(struct device *dev)
{
	omen_capture_lighting();
	return 0;
}

static int omen_rgb_thaw(struct device *dev)
{
	if (suspend_in_progress) {
		pr_info("Sleep aborted before S3, restoring keyboard lighting\n");
		suspend_in_progress = false;
		omen_restore_lighting();
	}
	return 0;
}

static const struct dev_pm_ops omen_rgb_pm_ops = {
	.suspend = omen_rgb_suspend,
	.poweroff = omen_rgb_suspend,
	.resume = omen_rgb_resume,
	.restore = omen_rgb_resume,
	.freeze = omen_rgb_freeze,
	.thaw = omen_rgb_thaw,
};

static struct platform_driver hp_wmi_driver = {
	.driver = {
		.name = DRIVER_NAME,
		.pm = &omen_rgb_pm_ops,
	},
	.remove = NULL,
};

static int __init hp_wmi_init(void)
{
	int bios_capable = wmi_has_guid(HPWMI_BIOS_GUID);
	int err;
	
	/* Print driver info */
	pr_info("== HP OMEN RGB Keyboard Driver v%s (kernel %s) by alessandromrc ==\n", 
		DRIVER_VERSION, UTS_RELEASE);
	
	if (!bios_capable) {
		pr_err("HP WMI BIOS GUID %s not found, driver not loaded\n", HPWMI_BIOS_GUID);
		return -ENODEV;
	}

	hp_wmi_platform_dev = platform_device_register_simple(DRIVER_NAME, -1, NULL, 0);
	if (IS_ERR(hp_wmi_platform_dev)) {
		pr_err("failed to register platform device\n");
		return PTR_ERR(hp_wmi_platform_dev);
	}

	err = platform_driver_probe(&hp_wmi_driver, hp_wmi_bios_setup);
	if (err) {
		pr_err("platform_driver_probe failed with %d\n", err);
		platform_device_unregister(hp_wmi_platform_dev);
		return err;
	}
	
	if (omen_hda_led_available())
		pr_info("Driver loaded successfully (RGB zones, animations, driver-side mute LED sync enabled)\n");
	else
		pr_info("Driver loaded successfully (RGB zones, animations)\n");
	return 0;
}
module_init(hp_wmi_init);

static void __exit hp_wmi_exit(void)
{
	/* Cleanup HDA LED control */
	omen_hda_led_cleanup();
	
	/* Cleanup input device */
	hp_wmi_input_cleanup();
	
	/* Stop animations and cleanup */
	animation_cleanup();
	flush_animation_state();
	omen_state_cleanup();

	omen_fan_cleanup();

	/* Cleanup zones */
	fourzone_cleanup();
	
	if (hp_wmi_platform_dev) {
		platform_device_unregister(hp_wmi_platform_dev);
		platform_driver_unregister(&hp_wmi_driver);
	}
	
	pr_info("Driver unloaded\n");
}
module_exit(hp_wmi_exit);
