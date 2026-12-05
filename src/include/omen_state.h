// SPDX-License-Identifier: GPL-3
/*
 * HP OMEN RGB Keyboard Driver - State Persistence
 *
 * State saving and loading functionality
 *
 * Author: alessandromrc
 */

#ifndef OMEN_STATE_H
#define OMEN_STATE_H

#include <linux/fs.h>
#include <linux/types.h>
#include "omen_zones.h"
#include "omen_animations.h"

#define STATE_FILE_PATH "/var/lib/omen-rgb-keyboard/state"

/**
 * struct omen_state_file - cached reference to a state file
 * @path: resolved path
 * @valid: whether @path has been resolved
 *
 * filp_open() of an absolute /var/lib path from a workqueue failed with
 * -ENOENT even though the file existed and was reachable from process
 * context (workers do not necessarily resolve the post-initramfs root).
 * State files are therefore resolved once in process context and reopened
 * through this cached path from the workers.
 */
struct omen_state_file {
	struct path path;
	bool valid;
};

int omen_state_file_get(struct omen_state_file *file, const char *path);
struct file *omen_state_file_open(const struct omen_state_file *file, int flags);
ssize_t omen_state_file_write(struct omen_state_file *file, const void *buf,
			      size_t len);
void omen_state_file_put(struct omen_state_file *file);

struct animation_state {
	enum animation_mode mode;
	int speed;
	int brightness;
	struct color_platform colors[ZONE_COUNT];
	struct gradient_config gradient;
};

/**
 * save_animation_state - Save current animation state to disk
 *
 * Note: Directory /var/lib/omen-rgb-keyboard is created by install.sh
 * We don't create it here to avoid kernel API compatibility issues
 */
void save_animation_state(void);

/**
 * load_animation_state - Load saved animation state from disk
 */
void load_animation_state(void);

/**
 * omen_read_state_file - Read a state file with kernel credentials
 *
 * Returns the number of bytes read or a negative errno.
 */
ssize_t omen_read_state_file(const char *path, void *buf, size_t len);

/**
 * flush_animation_state - Wait for a pending async save to finish
 */
void flush_animation_state(void);

/**
 * omen_state_cleanup - Release the cached animation state file path
 */
void omen_state_cleanup(void);

#endif /* OMEN_STATE_H */

