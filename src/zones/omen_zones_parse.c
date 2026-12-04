// SPDX-License-Identifier: GPL-3
/*
 * HP OMEN RGB Keyboard Driver - Zone Color Parsing
 *
 * See omen_zones_parse.h. Logic moved verbatim out of omen_zones.c's
 * parse_rgb(); behavior is unchanged, only the translation unit (the
 * debug log stayed behind in parse_rgb(), which pr_debug() isn't
 * available for in the standalone build).
 *
 * Author: alessandromrc
 */
#include "omen_zones_parse.h"

int zones_parse_rgb(const char *buf, struct color_platform *out)
{
	unsigned long rgb;
	int ret;
	union color_union {
		struct color_platform cp;
		int package;
	} repackager;

	ret = kstrtoul(buf, 16, &rgb);
	if (ret)
		return ret;
	if (rgb > 0xFFFFFF)
		return -EINVAL;

	repackager.package = rgb;
	*out = repackager.cp;
	return 0;
}
