// SPDX-License-Identifier: GPL-3
/*
 * HP OMEN RGB Keyboard Driver - Parser Compatibility Shim
 *
 * The *_parse.c files under src/fan, src/zones and src/animations hold the
 * driver's hand-rolled sysfs input parsers. They are built twice from the
 * same source: once as part of the kernel module (real kernel headers,
 * __KERNEL__ defined by kbuild) and once as plain userspace C for the
 * libFuzzer harnesses under fuzz/, so the exact code path the hardware
 * runs is what gets fuzzed, not a reimplementation of it.
 *
 * Only the handful of kernel-only helpers the parsers actually call are
 * shimmed here, matching their documented kernel behavior (lib/kstrtox.c,
 * lib/string.c, fs/sysfs/file.c). kstrtoul() in particular differs from
 * strtoul(3) in ways that matter for fuzzing fidelity: no leading
 * whitespace, no leading '-', and nothing but a single trailing '\n' may
 * follow the digits.
 *
 * Author: alessandromrc
 */
#ifndef OMEN_FUZZ_PARSE_COMPAT_H
#define OMEN_FUZZ_PARSE_COMPAT_H

#ifdef __KERNEL__

#include <asm/page.h>
#include <linux/ctype.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/types.h>

#else /* userspace (fuzzing) build */

#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

typedef unsigned char u8;

#ifndef __packed
#define __packed __attribute__((packed))
#endif

#ifndef PAGE_SIZE
#define PAGE_SIZE 4096
#endif

#ifndef E2BIG
#define E2BIG 7
#endif

static inline int kstrtoul(const char *s, unsigned int base, unsigned long *res)
{
	char *endp;
	unsigned long val;

	if (!s || !*s)
		return -EINVAL;
	if (isspace((unsigned char)*s) || *s == '-')
		return -EINVAL;
	if (*s == '+')
		s++;
	if (!*s)
		return -EINVAL;

	errno = 0;
	val = strtoul(s, &endp, base);
	if (endp == s)
		return -EINVAL;
	if (errno == ERANGE)
		return -ERANGE;
	if (*endp == '\n')
		endp++;
	if (*endp != '\0')
		return -EINVAL;

	*res = val;
	return 0;
}

/* Truncating copy; returns the copied length, or -E2BIG if src didn't fit. */
static inline ssize_t strscpy(char *dst, const char *src, size_t size)
{
	size_t len;

	if (size == 0)
		return -E2BIG;

	len = strnlen(src, size);
	if (len == size)
		return -E2BIG;

	memcpy(dst, src, len);
	dst[len] = '\0';
	return (ssize_t)len;
}

/* Trims leading and trailing whitespace in place. */
static inline char *strim(char *s)
{
	size_t len = strlen(s);

	while (len && isspace((unsigned char)s[len - 1]))
		s[--len] = '\0';
	while (isspace((unsigned char)*s))
		s++;
	return s;
}

/* Equal, ignoring a single trailing '\n' on either side. */
static inline bool sysfs_streq(const char *s1, const char *s2)
{
	while (*s1 && *s1 == *s2) {
		s1++;
		s2++;
	}
	if (*s1 == '\n' && !s1[1])
		s1++;
	if (*s2 == '\n' && !s2[1])
		s2++;
	return *s1 == *s2;
}

#endif /* __KERNEL__ */

#endif /* OMEN_FUZZ_PARSE_COMPAT_H */
