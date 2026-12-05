// SPDX-License-Identifier: GPL-3
/*
 * libFuzzer harness for omen_parse_gradient_config(), the
 * gradient_config sysfs attribute's token parser
 * (src/animations/omen_animations_parse.c). Build with fuzz/build.sh.
 *
 * Author: alessandromrc
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "omen_animations_parse.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	struct gradient_config cfg;
	char buf[600];
	size_t n = size < sizeof(buf) - 1 ? size : sizeof(buf) - 1;

	/*
	 * Linux's sysfs/kernfs write path always hands _store() callbacks
	 * a buffer with buf[count] readable and NUL (it allocates the
	 * buffer and NUL-terminates it itself); omen_parse_gradient_config
	 * relies on that via strscpy(local_buf, buf, count + 1). Passing
	 * libFuzzer's exact-size buffer directly violates that contract
	 * and reads one byte past it - a harness bug, not a driver one.
	 */
	memcpy(buf, data, n);
	buf[n] = '\0';

	(void)omen_parse_gradient_config(buf, n, &cfg);
	return 0;
}
