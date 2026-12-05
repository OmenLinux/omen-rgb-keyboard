// SPDX-License-Identifier: GPL-3
/*
 * libFuzzer harness for zones_parse_rgb(), the hex-color parser
 * behind the rgb_zones/N and rgb_zones/all attributes
 * (src/zones/omen_zones_parse.c). Build with fuzz/build.sh.
 *
 * Author: alessandromrc
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "omen_zones_parse.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	struct color_platform out;
	char buf[64];
	size_t n = size < sizeof(buf) - 1 ? size : sizeof(buf) - 1;

	memcpy(buf, data, n);
	buf[n] = '\0';

	(void)zones_parse_rgb(buf, &out);
	return 0;
}
