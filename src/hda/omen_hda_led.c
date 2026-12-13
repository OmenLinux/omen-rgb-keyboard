// SPDX-License-Identifier: GPL-3
/*
 * HP OMEN RGB Keyboard Driver - HDA LED Control
 *
 * HDA codec interface for controlling the mute button LED
 * Uses HDA verb commands to toggle the LED state
 *
 * Author: alessandromrc
 */

#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/pci.h>
#include <linux/string.h>
#include <linux/list.h>
#include <linux/workqueue.h>
#include <linux/namei.h>
#include <linux/fs.h>
#include <linux/mutex.h>
#include <linux/pm_runtime.h>
#include <linux/suspend.h>
#include <linux/version.h>
#include <sound/core.h>
#include <sound/hda_codec.h>
#include <sound/hwdep.h>

#include "omen_hda_led.h"
#include "omen_zones.h"

/*
 * The in-tree Realtek quirks (see bugzilla.kernel.org #214735) expose
 * hda::mute for the models they cover and drive the same codec coefficient.
 * This path exists for the models the kernel does not know yet, and it steps
 * aside whenever hda::mute is already there.
 */
static bool mute_led_enable = true;
module_param_named(mute_led, mute_led_enable, bool, 0444);
MODULE_PARM_DESC(mute_led,
		 "Drive the mute button LED through HDA coef verbs (default 1); ignored when the kernel already provides hda::mute");

/* HDA codec parameters */
#define OMEN_HDA_CODEC_NID     0x20    /* Node ID */
#define OMEN_HDA_VERB_SET_COEF 0x500   /* Set coefficient */
#define OMEN_HDA_VERB_SET_PROC 0x400   /* Set processing state */
#define OMEN_HDA_COEF_INDEX    0x0B    /* Coefficient index for LED */
#define OMEN_HDA_VERB_GET_PROC 0xC00   /* Get processing coefficient */
#define OMEN_HDA_LED_ON_VALUE  0x7778  /* Value to turn LED on */
#define OMEN_HDA_LED_OFF_VALUE 0x7774  /* Value to turn LED off */
/*
 * Only bits 3:2 of the coefficient drive the LED (same as the in-tree
 * alc245 coefbit fixup); the rest belongs to the Realtek driver.
 */
#define OMEN_HDA_LED_MASK      0x000C

/* Default card and codec address (hwC1D0 = card 1, device/codec 0) */
#define DEFAULT_HDA_CARD       1
#define DEFAULT_HDA_CODEC      0

static struct hda_codec *omen_codec = NULL;
static bool led_auto_control = true; /* Enable automatic LED control based on mute */
static bool external_mute_state = false;
static bool use_external_mute = false;
static bool hda_led_initialized = false;
static struct delayed_work codec_retry_work;
static int codec_retry_count = 0;
#define MAX_CODEC_RETRIES 20
#define CODEC_RETRY_DELAY_MS 5000  /* 5 seconds */

/*
 * The codec forgets the LED coefficient when it runtime-suspends (the
 * snd_hda_intel power_save default) and the Realtek driver re-initialises
 * it on resume, which can leave the LED lit. This happens whenever nobody
 * is writing mute_state, e.g. at the display manager before the user's
 * mute monitor starts. Watch for codec suspend/resume cycles and put the
 * LED back to the state we want once the codec is awake again.
 */
static DEFINE_MUTEX(led_lock);          /* omen_codec, led_desired, resync */
static bool led_desired;                /* LED state we want on the codec */
static bool led_resync_needed;
static u64 led_last_suspended_time;
static struct delayed_work led_resync_work;
static bool led_pm_notifier_registered;
#define LED_RESYNC_INTERVAL_MS 1000

/**
 * kernel_mute_led_exists - Check whether the kernel already drives the LED
 *
 * The in-tree Realtek fixups register an "hda::mute" LED classdev backed by
 * the same codec coefficient. When that exists, writing it from here would
 * only create a second writer.
 */
static bool kernel_mute_led_exists(void)
{
	struct path path;

	if (kern_path("/sys/class/leds/hda::mute", 0, &path))
		return false;

	path_put(&path);
	return true;
}

bool omen_hda_led_available(void)
{
	return mute_led_enable && !kernel_mute_led_exists();
}


/**
 * find_hda_codec_by_card_number - Find HDA codec by searching through devices
 * @card_num: Sound card number
 * @codec_addr: Codec address
 *
 * Searches for codec by iterating through all sound card devices.
 * This works for both traditional HDA and SOF drivers.
 *
 * Returns: pointer to hda_codec on success, NULL on failure
 */
static struct hda_codec *find_hda_codec_by_card_number(int card_num, int codec_addr)
{
	struct snd_card *card;
	struct list_head *p;
	struct hda_codec *found_codec = NULL;
	int hwdep_count = 0;
	/* Get the sound card */
	card = snd_card_ref(card_num);
	if (!card) {
		pr_debug("Sound card %d not found or not ready yet\n", card_num);
		return NULL;
	}
	
	pr_debug("Searching for codec %d on card %d (%s)\n", 
		 codec_addr, card_num, card->shortname);
	
	/* Iterate through all devices registered with this sound card */
	list_for_each(p, &card->devices) {
		struct snd_device *dev = list_entry(p, struct snd_device, list);
		
		/* Check if this is a hwdep device */
		if (dev->type == SNDRV_DEV_HWDEP) {
			struct snd_hwdep *hwdep = dev->device_data;

			hwdep_count++;
			if (hwdep && hwdep->private_data) {
				struct hda_codec *codec = hwdep->private_data;

				/* Check if this is the codec we're looking for */
				if (codec->core.addr == codec_addr) {
					pr_debug("Found hwdep device with codec at addr %d (vendor:0x%x)\n",
						 codec->core.addr, codec->core.vendor_id);
					found_codec = codec;
					pr_info("Found HDA codec on card %d, addr %d: %s\n",
						card_num, codec_addr, codec->core.chip_name);
					/* Don't unref card - we're keeping the reference */
					return found_codec;
				}
			}
		}
	}
	
	pr_debug("Codec %d not found on card %d (hwdep devices: %d)\n",
		 codec_addr, card_num, hwdep_count);
	if (card_num == DEFAULT_HDA_CARD && !hwdep_count)
		pr_info("Card %d (%s) is present but HDA codec hwdep is not registered yet\n",
			card_num, card->shortname);
	snd_card_unref(card);
	return NULL;
}

/**
 * is_realtek_or_compatible_codec - Check if codec is suitable for LED control
 * @codec: HDA codec to check
 *
 * Returns: true if codec is Realtek or other compatible audio codec, false for GPU codecs
 */
static bool is_realtek_or_compatible_codec(struct hda_codec *codec)
{
	unsigned int vendor_id;
	
	if (!codec)
		return false;
	
	vendor_id = codec->core.vendor_id >> 16;
	
	/* Realtek codecs (0x10ec) - preferred */
	if (vendor_id == 0x10ec) {
		pr_debug("Found Realtek codec: 0x%08x\n", codec->core.vendor_id);
		return true;
	}
	
	/* Conexant (0x14f1), IDT/Sigmatel (0x111d), Cirrus (0x1013) - also good */
	if (vendor_id == 0x14f1 || vendor_id == 0x111d || vendor_id == 0x1013) {
		pr_debug("Found compatible audio codec: 0x%08x\n", codec->core.vendor_id);
		return true;
	}
	
	/* Skip NVIDIA (0x10de), AMD (0x1002), Intel (0x8086) HDMI/DP codecs */
	if (vendor_id == 0x10de || vendor_id == 0x1002 || vendor_id == 0x8086) {
		pr_debug("Skipping GPU/HDMI codec: 0x%08x\n", codec->core.vendor_id);
		return false;
	}
	
	/* For unknown vendors, accept them as potential candidates */
	pr_debug("Found unknown vendor codec: 0x%08x\n", codec->core.vendor_id);
	return true;
}

/**
 * release_hda_codec_ref - Drop a card reference acquired during codec lookup
 * @codec: HDA codec whose card reference should be released
 */
static void release_hda_codec_ref(struct hda_codec *codec)
{
	if (codec && codec->card)
		snd_card_unref(codec->card);
}

/**
 * find_suitable_hda_codec - Find a Realtek/compatible HDA codec for LED control
 *
 * Scans sound cards looking for an audio codec suitable for mute LED verbs.
 * GPU HDMI/DP codecs are ignored. The default card (usually hwC1D0) is tried
 * first so laptop Realtek codecs win over earlier-probing GPU codecs.
 *
 * Returns: pointer to hda_codec on success, NULL on failure
 */
static struct hda_codec *find_suitable_hda_codec(void)
{
	struct hda_codec *codec;
	int card_order[8];
	int i, card_idx;
	bool saw_gpu_codec = false;

	/* Prefer the laptop audio card before scanning GPU HDMI cards */
	card_order[0] = DEFAULT_HDA_CARD;
	card_idx = 1;
	for (i = 0; i < 8; i++) {
		if (i != DEFAULT_HDA_CARD)
			card_order[card_idx++] = i;
	}

	for (i = 0; i < 8; i++) {
		int card_num = card_order[i];
		int codec_addr;

		for (codec_addr = 0; codec_addr < 4; codec_addr++) {
			codec = find_hda_codec_by_card_number(card_num, codec_addr);
			if (!codec)
				continue;

			if (is_realtek_or_compatible_codec(codec)) {
				pr_info("Selected audio codec on card %d, addr %d (vendor: 0x%04x)\n",
					card_num, codec_addr, codec->core.vendor_id >> 16);
				return codec;
			}

			saw_gpu_codec = true;
			pr_debug("Ignoring unsuitable codec on card %d, addr %d: %s\n",
				 card_num, codec_addr, codec->core.chip_name);
			release_hda_codec_ref(codec);
		}
	}

	if (saw_gpu_codec)
		pr_info("Found GPU HDMI codec(s) but no suitable audio codec yet; will keep retrying\n");

	return NULL;
}

/**
 * omen_hda_led_write_coef - Write the LED bits of the coefficient
 * @on: true to turn LED on, false to turn it off
 *
 * The codec must be powered and led_lock held. Only bits 3:2 of the
 * coefficient are changed so the Realtek driver's other settings survive.
 *
 * Returns: 0 on success, negative error code on failure
 */
static int omen_hda_led_write_coef(bool on)
{
	unsigned int cur, val;
	int ret;

	ret = snd_hda_codec_write(omen_codec, OMEN_HDA_CODEC_NID, 0,
				  OMEN_HDA_VERB_SET_COEF, OMEN_HDA_COEF_INDEX);
	if (ret < 0) {
		pr_err("Failed to set coefficient index: %d\n", ret);
		return ret;
	}
	cur = snd_hda_codec_read(omen_codec, OMEN_HDA_CODEC_NID, 0,
				 OMEN_HDA_VERB_GET_PROC, 0);

	if (cur > 0xffff) {
		/* Read failed; fall back to the known full values. */
		val = on ? OMEN_HDA_LED_ON_VALUE : OMEN_HDA_LED_OFF_VALUE;
	} else {
		val = (cur & ~OMEN_HDA_LED_MASK) |
		      ((on ? OMEN_HDA_LED_ON_VALUE : OMEN_HDA_LED_OFF_VALUE) &
		       OMEN_HDA_LED_MASK);
		if (val == cur)
			return 0;
	}

	ret = snd_hda_codec_write(omen_codec, OMEN_HDA_CODEC_NID, 0,
				  OMEN_HDA_VERB_SET_COEF, OMEN_HDA_COEF_INDEX);
	if (ret >= 0)
		ret = snd_hda_codec_write(omen_codec, OMEN_HDA_CODEC_NID, 0,
					  OMEN_HDA_VERB_SET_PROC, val);
	if (ret < 0) {
		pr_err("Failed to set LED state: %d\n", ret);
		return ret;
	}
	return 0;
}

/**
 * omen_hda_led_set_internal - Internal function to set LED state
 * @on: true to turn LED on, false to turn it off
 *
 * Records @on as the wanted state and writes it, waking the codec if it
 * is runtime-suspended so the write is not lost. Caller holds led_lock.
 *
 * Returns: 0 on success, negative error code on failure
 */
static int omen_hda_led_set_internal(bool on)
{
	int ret;

	lockdep_assert_held(&led_lock);

	led_desired = on;

	if (!omen_codec) {
		pr_err("HDA codec not initialized\n");
		return -ENODEV;
	}

	snd_hda_power_up_pm(omen_codec);
	ret = omen_hda_led_write_coef(on);
	snd_hda_power_down_pm(omen_codec);
	if (ret < 0)
		return ret;

	led_resync_needed = false;
	pr_info("Mute LED turned %s\n", on ? "ON" : "OFF");
	return 0;
}

static int omen_codec_get_if_active(struct device *dev)
{
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 9, 0)
	return pm_runtime_get_if_active(dev);
#elif LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0)
	return pm_runtime_get_if_active(dev, true);
#else
	return pm_runtime_get_if_in_use(dev);
#endif
}

/**
 * led_resync_work_handler - Restore the LED after the codec power-cycled
 *
 * Runs as deferrable work, so it never wakes an idle CPU, and it never
 * wakes the codec: it only notices that the codec has been suspended since
 * the last look and, once the codec is active again, rewrites the LED bits.
 * In steady state it sends no verbs at all.
 */
static void led_resync_work_handler(struct work_struct *work)
{
	struct device *dev;
	u64 suspended;
	int active;

	mutex_lock(&led_lock);
	if (!hda_led_initialized || !omen_codec)
		goto out;

	dev = &omen_codec->core.dev;
	suspended = pm_runtime_suspended_time(dev);
	if (suspended != led_last_suspended_time) {
		led_last_suspended_time = suspended;
		led_resync_needed = true;
	}
	if (!led_resync_needed)
		goto out;

	active = omen_codec_get_if_active(dev);
	if (active == 0)
		goto out;	/* still suspended: retry next tick */

	if (omen_hda_led_write_coef(led_desired) == 0) {
		led_resync_needed = false;
		pr_debug("Mute LED restored to %s after codec power cycle\n",
			 led_desired ? "ON" : "OFF");
	}
	if (active > 0) {
		pm_runtime_mark_last_busy(dev);
		pm_runtime_put_autosuspend(dev);
	}
out:
	if (hda_led_initialized)
		queue_delayed_work(system_power_efficient_wq, &led_resync_work,
				   msecs_to_jiffies(LED_RESYNC_INTERVAL_MS));
	mutex_unlock(&led_lock);
}

/* System resume re-inits the codec too; resync without waiting a tick. */
static int omen_hda_led_pm_notify(struct notifier_block *nb,
				  unsigned long action, void *data)
{
	if (action == PM_POST_SUSPEND || action == PM_POST_HIBERNATION ||
	    action == PM_POST_RESTORE) {
		mutex_lock(&led_lock);
		led_resync_needed = true;
		if (hda_led_initialized)
			mod_delayed_work(system_power_efficient_wq,
					 &led_resync_work, 0);
		mutex_unlock(&led_lock);
	}
	return NOTIFY_DONE;
}

static struct notifier_block omen_hda_led_pm_nb = {
	.notifier_call = omen_hda_led_pm_notify,
};

/* Start watching the codec once it has been found. Caller holds led_lock. */
static void omen_hda_led_codec_ready(void)
{
	led_last_suspended_time =
		pm_runtime_suspended_time(&omen_codec->core.dev);
	omen_hda_led_set_internal(use_external_mute ? external_mute_state : false);
	omen_zones_mute_attrs_enable(true);
	queue_delayed_work(system_power_efficient_wq, &led_resync_work,
			   msecs_to_jiffies(LED_RESYNC_INTERVAL_MS));
}

/**
 * omen_hda_led_set - Set the mute button LED state
 * @on: true to turn LED on, false to turn it off
 *
 * Sends HDA verb commands to control the mute button LED:
 * 1. Set coefficient index (0x500, 0x0B)
 * 2. Set LED state (0x400, 0x7778 for on or 0x7774 for off)
 *
 * Returns: 0 on success, negative error code on failure
 */
int omen_hda_led_set(bool on)
{
	int ret;

	if (!hda_led_initialized)
		return -ENODEV;

	mutex_lock(&led_lock);
	ret = omen_hda_led_set_internal(on);
	mutex_unlock(&led_lock);
	if (ret == 0) {
		pr_debug("Mute LED turned %s (manual override)\n", on ? "on" : "off");
	}
	
	return ret;
}


/**
 * codec_retry_work_handler - Delayed work handler for retrying codec discovery
 * @work: Delayed work structure
 *
 * Retries finding the HDA codec asynchronously without blocking driver init
 */
static void codec_retry_work_handler(struct work_struct *work)
{
	struct hda_codec *codec;

	/*
	 * The in-tree Realtek quirk may register hda::mute only after the
	 * check in omen_hda_led_init(), and the codec usually shows up on a
	 * retry, so the check has to be repeated here: otherwise this path
	 * grabs the same coefficient the kernel already drives.
	 */
	if (kernel_mute_led_exists()) {
		pr_info("Kernel drives the mute LED via hda::mute; stopping codec discovery\n");
		codec_retry_count = 0;
		return;
	}

	codec_retry_count++;

	pr_debug("Retry attempt %d/%d: searching for HDA codec\n",
		 codec_retry_count, MAX_CODEC_RETRIES);

	/* Try to find a suitable audio codec (Realtek, etc.) */
	codec = find_suitable_hda_codec();

	if (codec) {
		/* The quirk can register between the check above and this point. */
		if (kernel_mute_led_exists()) {
			pr_info("Kernel registered hda::mute meanwhile; not taking over the mute LED\n");
			release_hda_codec_ref(codec);
			codec_retry_count = 0;
			return;
		}

		pr_info("HDA codec found on retry attempt %d\n", codec_retry_count);
		pr_info("HDA LED control initialized successfully (after retry)\n");
		pr_info("Mute LED will be controlled via userspace daemon (PipeWire/Bluetooth)\n");
		
		/* Sync LED: honor mute_state already written before codec was ready */
		mutex_lock(&led_lock);
		omen_codec = codec;
		if (led_auto_control)
			omen_hda_led_codec_ready();
		mutex_unlock(&led_lock);
		
		codec_retry_count = 0; /* Reset counter */
		return;
	}

	/* If we haven't exhausted retries, schedule another attempt */
	if (codec_retry_count < MAX_CODEC_RETRIES) {
		pr_debug("Codec not found, scheduling retry %d/%d in %d seconds\n",
			 codec_retry_count + 1, MAX_CODEC_RETRIES,
			 CODEC_RETRY_DELAY_MS / 1000);
		schedule_delayed_work(&codec_retry_work,
				      msecs_to_jiffies(CODEC_RETRY_DELAY_MS));
	} else {
		pr_warn("Failed to find HDA codec after all %d retry attempts\n",
			MAX_CODEC_RETRIES);
		codec_retry_count = 0; /* Reset counter */
	}
}


/**
 * omen_hda_led_init - Initialize HDA LED control
 *
 * Finds the HDA codec and initializes LED control
 *
 * Returns: 0 on success, negative error code on failure
 */
int omen_hda_led_init(void)
{
	if (!mute_led_enable) {
		pr_info("HDA mute LED control disabled (mute_led=0)\n");
		return 0;
	}

	if (kernel_mute_led_exists()) {
		pr_info("Kernel already drives the mute LED via hda::mute; driver-side HDA mute LED control stays off\n");
		return 0;
	}

	pr_debug("Initializing HDA LED control\n");

	hda_led_initialized = true;

	/* omen_hda_led_cleanup() cancels these unconditionally */
	INIT_DELAYED_WORK(&codec_retry_work, codec_retry_work_handler);
	INIT_DEFERRABLE_WORK(&led_resync_work, led_resync_work_handler);

	if (!register_pm_notifier(&omen_hda_led_pm_nb))
		led_pm_notifier_registered = true;

	mutex_lock(&led_lock);
	omen_codec = find_suitable_hda_codec();
	mutex_unlock(&led_lock);

	if (!omen_codec) {
		pr_info("Codec not found on default card %d yet, will scan again asynchronously\n",
			DEFAULT_HDA_CARD);
		pr_warn("Could not find HDA codec for LED control on any card\n");
		pr_warn("Mute LED functionality will not be available until codec is ready\n");
		pr_info("Will retry codec discovery asynchronously (up to %d attempts, every %d seconds)\n",
			MAX_CODEC_RETRIES, CODEC_RETRY_DELAY_MS / 1000);

		codec_retry_count = 0;

		schedule_delayed_work(&codec_retry_work, msecs_to_jiffies(CODEC_RETRY_DELAY_MS));

		return 0;
	}

	pr_info("HDA LED control initialized successfully\n");
	pr_info("Mute LED will be controlled via userspace daemon (PipeWire/Bluetooth)\n");
	
	mutex_lock(&led_lock);
	if (led_auto_control)
		omen_hda_led_codec_ready();
	mutex_unlock(&led_lock);

	return 0;
}

/**
 * omen_hda_led_cleanup - Cleanup HDA LED control
 *
 * Releases resources used by HDA LED control
 */
void omen_hda_led_cleanup(void)
{
	if (!hda_led_initialized)
		return;

	omen_zones_mute_attrs_enable(false);

	if (led_pm_notifier_registered) {
		unregister_pm_notifier(&omen_hda_led_pm_nb);
		led_pm_notifier_registered = false;
	}

	mutex_lock(&led_lock);
	hda_led_initialized = false;
	/* Disable auto control */
	led_auto_control = false;
	mutex_unlock(&led_lock);

	cancel_delayed_work_sync(&codec_retry_work);
	cancel_delayed_work_sync(&led_resync_work);
	codec_retry_count = 0;

	/* Turn off LED before releasing the card reference held at discovery. */
	mutex_lock(&led_lock);
	if (omen_codec) {
		omen_hda_led_set_internal(false);
		if (omen_codec->card)
			snd_card_unref(omen_codec->card);
		omen_codec = NULL;
		pr_info("HDA LED control cleaned up\n");
	}
	mutex_unlock(&led_lock);
}

/**
 * omen_hda_led_set_mute_state - Set mute state from userspace
 * @muted: true if muted, false if unmuted
 *
 * Allows userspace daemon (e.g., PipeWire monitor) to notify kernel
 * about mute state changes. When this is used, ALSA control checking
 * is bypassed in favor of the external state.
 *
 * Returns: 0 on success
 */
int omen_hda_led_set_mute_state(bool muted)
{
	int ret;

	if (!hda_led_initialized)
		return -ENODEV;

	mutex_lock(&led_lock);
	external_mute_state = muted;
	use_external_mute = true;

	if (!led_auto_control) {
		mutex_unlock(&led_lock);
		return -EIO;
	}
	if (!omen_codec) {
		/* State is kept for when codec appears (retry worker or next boot). */
		led_desired = muted;
		mutex_unlock(&led_lock);
		pr_debug("Mute LED: %s queued (HDA codec not ready yet)\n",
			 muted ? "ON" : "OFF");
		return 0;
	}

	pr_info("Setting mute LED to %s (from userspace)\n", muted ? "ON" : "OFF");
	ret = omen_hda_led_set_internal(muted);
	mutex_unlock(&led_lock);
	if (ret < 0)
		pr_warn("HDA mute LED update failed: %d\n", ret);
	return ret;
}
