// SPDX-License-Identifier: GPL-3
/*
 * HP OMEN RGB Keyboard Driver - Zone Color Parsing
 *
 * struct color_platform and the hex-color parser live here, split out
 * of omen_zones.c/.h, so they build standalone (see
 * omen_fuzz_parse_compat.h) and can be fuzzed under fuzz/. omen_zones.h
 * includes this header for the struct definition.
 *
 * Author: alessandromrc
 */
#ifndef OMEN_ZONES_PARSE_H
#define OMEN_ZONES_PARSE_H

#include "omen_fuzz_parse_compat.h"

#define ZONE_COUNT 4

struct color_platform {
	u8 blue;
	u8 green;
	u8 red;
} __packed;

/**
 * zones_parse_rgb - Parse a hex RGB color string ("RRGGBB") into a color
 * @buf: NUL-terminated input, e.g. "FF0000"
 * @out: Receives the parsed color on success
 *
 * Returns: 0 on success, a negative error code otherwise.
 */
int zones_parse_rgb(const char *buf, struct color_platform *out);

#endif /* OMEN_ZONES_PARSE_H */
