// SPDX-License-Identifier: GPL-3
/*
 * HP OMEN RGB Keyboard Driver - Gradient Config Parsing
 *
 * struct gradient_config/gradient_group and the gradient_config sysfs
 * attribute's parser live here, split out of omen_animations.c/.h, so
 * they build standalone (see omen_fuzz_parse_compat.h) and can be
 * fuzzed under fuzz/. omen_animations.h includes this header for the
 * struct definitions.
 *
 * Author: alessandromrc
 */
#ifndef OMEN_ANIMATIONS_PARSE_H
#define OMEN_ANIMATIONS_PARSE_H

#include "omen_fuzz_parse_compat.h"
#include "omen_zones_parse.h"

/* Gradient animation constants */
#define GRADIENT_MAX_COLORS 16
#define GRADIENT_MAX_GROUPS 4

struct gradient_group {
	u8 zone_mask;
	u8 color_count;
	struct color_platform colors[GRADIENT_MAX_COLORS];
};

struct gradient_config {
	u8 group_count;
	struct gradient_group groups[GRADIENT_MAX_GROUPS];
};

/**
 * omen_parse_gradient_config - Parse the gradient_config sysfs attribute
 * @buf: Input, e.g. "0,1:FF0000,00FF00;2,3:0000FF"
 * @count: Length of buf
 * @out: Zeroed and filled on success; left partially written on failure
 *
 * Groups are separated by ';', each group is "<zones>:<colors>" where
 * zones are comma-separated zone indices and colors are comma-separated
 * hex RGB values. Does not touch gradient_cfg or any other global state.
 *
 * Returns: 0 on success, a negative error code otherwise.
 */
int omen_parse_gradient_config(const char *buf, size_t count,
				struct gradient_config *out);

#endif /* OMEN_ANIMATIONS_PARSE_H */
