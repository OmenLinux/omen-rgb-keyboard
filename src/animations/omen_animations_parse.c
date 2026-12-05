// SPDX-License-Identifier: GPL-3
/*
 * HP OMEN RGB Keyboard Driver - Gradient Config Parsing
 *
 * See omen_animations_parse.h. Logic moved verbatim out of
 * omen_animations.c's gradient_config_set(); behavior is unchanged,
 * only the translation unit and that the result is written to a
 * caller-supplied struct instead of a local one.
 *
 * Author: alessandromrc
 */
#include "omen_animations_parse.h"

int omen_parse_gradient_config(const char *buf, size_t count,
				struct gradient_config *out)
{
	char local_buf[512];
	char *group_str, *groups_ptr;
	int g = 0;

	if (count == 0)
		return -EINVAL;

	memset(out, 0, sizeof(*out));

	if (count >= sizeof(local_buf))
		return -EINVAL;

	strscpy(local_buf, buf, count + 1);

	/* Strip trailing newline */
	if (local_buf[count - 1] == '\n')
		local_buf[count - 1] = '\0';

	groups_ptr = local_buf;

	/* Parse groups separated by ';' */
	while ((group_str = strsep(&groups_ptr, ";")) != NULL) {
		char *zones_str, *colors_str, *token;
		char *zones_ptr, *colors_ptr;
		struct gradient_group *grp;

		if (*group_str == '\0')
			continue;

		if (g >= GRADIENT_MAX_GROUPS)
			return -EINVAL;

		grp = &out->groups[g];

		/* Split on ':' to get zones and colors */
		zones_str = strsep(&group_str, ":");
		colors_str = group_str;

		if (!zones_str || !colors_str || *colors_str == '\0')
			return -EINVAL;

		/* Parse zone numbers */
		zones_ptr = zones_str;
		grp->zone_mask = 0;
		while ((token = strsep(&zones_ptr, ",")) != NULL) {
			unsigned long zone_num;

			if (kstrtoul(token, 10, &zone_num))
				return -EINVAL;
			if (zone_num >= ZONE_COUNT)
				return -EINVAL;

			grp->zone_mask |= (1 << zone_num);
		}

		if (grp->zone_mask == 0)
			return -EINVAL;

		/* Parse hex colors */
		colors_ptr = colors_str;
		grp->color_count = 0;
		while ((token = strsep(&colors_ptr, ",")) != NULL) {
			unsigned long rgb;

			if (grp->color_count >= GRADIENT_MAX_COLORS)
				return -EINVAL;

			if (kstrtoul(token, 16, &rgb))
				return -EINVAL;
			if (rgb > 0xFFFFFF)
				return -EINVAL;

			grp->colors[grp->color_count].red = (rgb >> 16) & 0xFF;
			grp->colors[grp->color_count].green = (rgb >> 8) & 0xFF;
			grp->colors[grp->color_count].blue = rgb & 0xFF;
			grp->color_count++;
		}

		if (grp->color_count == 0)
			return -EINVAL;

		g++;
	}

	out->group_count = g;

	if (out->group_count == 0)
		return -EINVAL;

	return 0;
}
