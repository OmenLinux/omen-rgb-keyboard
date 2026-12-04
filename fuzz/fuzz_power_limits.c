// SPDX-License-Identifier: GPL-3
/*
 * libFuzzer harness for fan_parse_power_limits(), the power_limits
 * sysfs attribute parser (src/fan/omen_fan_parse.c). Build with
 * fuzz/build.sh.
 *
 * Author: alessandromrc
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "omen_fan_parse.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	unsigned int pl1, pl2;
	char buf[256];
	size_t n = size < sizeof(buf) - 1 ? size : sizeof(buf) - 1;

	/*
	 * A real sysfs write always lands NUL-terminated in the kernel
	 * buffer the _store() callback sees; strscpy()/sscanf() inside
	 * the parser rely on that.
	 */
	memcpy(buf, data, n);
	buf[n] = '\0';

	(void)fan_parse_power_limits(buf, 0, &pl1, &pl2);
	return 0;
}
