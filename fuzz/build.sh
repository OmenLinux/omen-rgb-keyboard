#!/usr/bin/env bash
# Builds every fuzz_*.c harness against the real driver parsers
# (src/*/omen_*_parse.c) with libFuzzer + ASan + UBSan. Needs clang.
#
# Usage: fuzz/build.sh [output-dir]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${1:-$ROOT/fuzz/bin}"
mkdir -p "$OUT"

# _GNU_SOURCE must come from the command line, not a header: strsep()
# and strnlen() are hidden behind it on glibc under strict -std=c11,
# and some harnesses include <string.h> themselves before any project
# header gets a chance to request it.
CFLAGS=(-std=c11 -D_GNU_SOURCE -g -O1 -Wall -Wextra
	"-fsanitize=fuzzer,address,undefined"
	-I "$ROOT/src/include")

PARSERS=(
	"$ROOT/src/fan/omen_fan_parse.c"
	"$ROOT/src/zones/omen_zones_parse.c"
	"$ROOT/src/animations/omen_animations_parse.c"
)

for harness in "$ROOT"/fuzz/fuzz_*.c; do
	name="$(basename "${harness%.c}")"
	echo "building $name"
	clang "${CFLAGS[@]}" "$harness" "${PARSERS[@]}" -o "$OUT/$name"
done
