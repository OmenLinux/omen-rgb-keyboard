// SPDX-License-Identifier: GPL-3
/*
 * HP OMEN RGB Keyboard Driver - Fan Curve String Parsing
 *
 * See omen_fan_parse.h. Logic moved verbatim out of omen_fan.c; behavior
 * is unchanged, only the translation unit.
 *
 * Author: alessandromrc
 */
#include "omen_fan_parse.h"

bool fan_curve_span_is(const char *s, const char *end, const char *word)
{
	size_t n = strlen(word);

	if (s > end || (size_t)(end - s) < n)
		return false;
	if (memcmp(s, word, n))
		return false;
	if ((size_t)(end - s) == n)
		return true;
	return s[n] == '\n' || s[n] == '\r' || s[n] == ' ' || s[n] == '\t';
}

const char *fan_skip_ws(const char *p, const char *end)
{
	while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
		p++;
	return p;
}

int fan_parse_dec(const char **pp, const char *end, int max, int *out)
{
	const char *p = *pp;
	unsigned int v = 0;
	bool any = false;

	if (max < 0)
		return -EINVAL;
	while (p < end && *p >= '0' && *p <= '9') {
		unsigned int d = *p - '0';

		if (v > (unsigned int)max / 10 ||
		    (v == (unsigned int)max / 10 && d > (unsigned int)max % 10))
			return -EINVAL;
		v = v * 10u + d;
		any = true;
		p++;
	}
	if (!any)
		return -EINVAL;
	*out = (int)v;
	*pp = p;
	return 0;
}

int fan_curve_parse_speed(const char **pp, const char *end,
			   int learned, int *pct)
{
	const char *p = *pp;
	int v;

	if (fan_curve_span_is(p, end, "max")) {
		*pct = 100;
		*pp = p + 3;
		return 0;
	}

	if (fan_parse_dec(&p, end, 20000, &v))
		return -EINVAL;
	if (v <= 100) {
		*pct = v;
		*pp = p;
		return 0;
	}
	if (learned < 1000 || learned > 20000)
		return -EINVAL;
	/* Round so the stored percent maps back onto the requested RPM. */
	v = (int)(((long long)v * 100 + learned / 2) / learned);
	if (v < 1)
		v = 1;
	if (v > 100)
		v = 100;
	*pct = v;
	*pp = p;
	return 0;
}

int fan_curve_parse_points(const char *buf, size_t count, int learned,
			    int *temps, int *pcts, int *out_n)
{
	const char *end, *p;
	int npt = 0;

	if (!buf || count > PAGE_SIZE)
		return -EINVAL;
	end = buf + count;
	p = fan_skip_ws(buf, end);
	while (npt < MAX_CURVE_POINTS) {
		int t, pct;

		p = fan_skip_ws(p, end);
		if (p >= end)
			break;
		if (fan_parse_dec(&p, end, 120, &t) || p >= end || *p != ':')
			return -EINVAL;
		p++;
		if (fan_curve_parse_speed(&p, end, learned, &pct))
			return -EINVAL;
		temps[npt] = t;
		pcts[npt] = pct;
		npt++;
	}
	p = fan_skip_ws(p, end);
	if (p < end || npt < 2)
		return -EINVAL;
	*out_n = npt;
	return 0;
}

int fan_parse_power_limits(const char *buf, unsigned int default_value,
			    unsigned int *pl1, unsigned int *pl2)
{
	char line[32];
	char extra;

	if (strscpy(line, buf, sizeof(line)) < 0)
		return -EINVAL;
	strim(line);

	if (sysfs_streq(line, "default") || sysfs_streq(line, "0 0")) {
		*pl1 = default_value;
		*pl2 = default_value;
	} else if (sscanf(line, "%3u %3u %c", pl1, pl2, &extra) != 2) {
		return -EINVAL;
	}

	if (*pl1 > 254 || *pl2 > 254)
		return -EINVAL;
	if (*pl2 < *pl1)
		return -EINVAL;

	return 0;
}
