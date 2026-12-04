// SPDX-License-Identifier: GPL-3
/*
 * HP OMEN RGB Keyboard Driver - Fan Curve String Parsing
 *
 * Pure, allocation-free parsing for the fan_curve/gpu_fan_curve and
 * power_limits sysfs attributes, split out of omen_fan.c so it can be
 * built standalone (see omen_fuzz_parse_compat.h) and fuzzed under
 * fuzz/. Holds no mutex, touches no hardware or global state.
 *
 * Author: alessandromrc
 */
#ifndef OMEN_FAN_PARSE_H
#define OMEN_FAN_PARSE_H

#include "omen_fuzz_parse_compat.h"

#define MAX_CURVE_POINTS 8

/* Word match that never reads past end. */
bool fan_curve_span_is(const char *s, const char *end, const char *word);

const char *fan_skip_ws(const char *p, const char *end);

/* Decimal in [0, max]. Stops before the running total can wrap. */
int fan_parse_dec(const char **pp, const char *end, int max, int *out);

/*
 * 0-100 is a percent (100 and "max" are the measured hardware max). A
 * number above 100 is an RPM, stored as the matching percent. Only bytes
 * in [*pp, end) are examined.
 */
int fan_curve_parse_speed(const char **pp, const char *end, int learned,
			   int *pct);

/* Fills temps/pcts (each sized MAX_CURVE_POINTS). Does not touch the
 * live curves.
 */
int fan_curve_parse_points(const char *buf, size_t count, int learned,
			    int *temps, int *pcts, int *out_n);

/*
 * Parses the power_limits attribute: "default", "0 0", or "<pl1> <pl2>"
 * (each 0-254, pl2 >= pl1). default_value is the sentinel to report for
 * "default"/"0 0" (HP_POWER_LIMIT_DEFAULT on the kernel side). Leaves
 * hardware/global state untouched.
 */
int fan_parse_power_limits(const char *buf, unsigned int default_value,
			    unsigned int *pl1, unsigned int *pl2);

#endif /* OMEN_FAN_PARSE_H */
