// SPDX-License-Identifier: GPL-3
/*
 * libFuzzer harness for fan_curve_parse_points(), the hand-rolled
 * parser behind the fan_curve/gpu_fan_curve sysfs attributes
 * (src/fan/omen_fan_parse.c). Build with fuzz/build.sh.
 *
 * Author: alessandromrc
 */
#include <stddef.h>
#include <stdint.h>

#include "omen_fan_parse.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	int temps[MAX_CURVE_POINTS];
	int pcts[MAX_CURVE_POINTS];
	int out_n = 0;
	int learned;

	if (size < 1)
		return 0;

	/*
	 * First byte picks the "learned" hardware-max RPM, which also
	 * exercises the out-of-[1000,20000]-range fallback branch in
	 * fan_curve_parse_speed(). The rest of the input is the buffer a
	 * sysfs write would deliver.
	 */
	learned = 500 + (int)data[0] * 100;

	(void)fan_curve_parse_points((const char *)data + 1, size - 1,
				      learned, temps, pcts, &out_n);
	return 0;
}
