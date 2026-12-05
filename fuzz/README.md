# Fuzzing the sysfs parsers

The driver's sysfs `_store()` callbacks hand-parse user-writable strings
in kernel context (`fan_curve`, `gpu_fan_curve`, `power_limits`,
`rgb_zones/*`, `gradient_config`). A bug there is a kernel bug, not just
a rejected write, so the parsing logic is split out into standalone
files that build both inside the kernel module and as plain userspace
C, and fuzzed here with libFuzzer:

| Harness | Parser | Source |
|---|---|---|
| `fuzz_fan_curve` | `fan_curve_parse_points()` | `src/fan/omen_fan_parse.c` |
| `fuzz_power_limits` | `fan_parse_power_limits()` | `src/fan/omen_fan_parse.c` |
| `fuzz_zones_rgb` | `zones_parse_rgb()` | `src/zones/omen_zones_parse.c` |
| `fuzz_gradient_config` | `omen_parse_gradient_config()` | `src/animations/omen_animations_parse.c` |

`src/include/omen_fuzz_parse_compat.h` is what makes this possible: the
parser files include it instead of pulling in kernel headers directly,
and it provides a `__KERNEL__`-gated shim (`kstrtoul`, `strscpy`,
`strim`, `sysfs_streq`, `u8`, `PAGE_SIZE`) so the *exact* code the
kernel module runs is what gets fuzzed — not a reimplementation of it.
The shim's `kstrtoul` deliberately does not behave like libc's
`strtoul(3)`: no leading whitespace, no leading `-`, and nothing but a
single trailing `\n` may follow the digits, matching `lib/kstrtox.c`.

## Building and running locally

Needs `clang` with libFuzzer support (on Linux, `apt install clang` is
usually enough; Xcode's clang on macOS does not ship the libFuzzer
runtime, so this only runs on Linux):

```bash
./fuzz/build.sh                                # writes binaries to fuzz/bin/
mkdir -p fuzz/out/fan_curve
./fuzz/bin/fuzz_fan_curve fuzz/out/fan_curve fuzz/corpus/fan_curve
```

libFuzzer writes every new input it finds interesting into the first
corpus directory given to it, so that one should be a scratch directory
(`fuzz/out/...`, already gitignored) — pass the curated seeds in
`fuzz/corpus/...` as a second, read-only directory instead of fuzzing
directly into it, or a short run will dump hundreds of generated inputs
back into the tracked seed corpus.

Add `-max_total_time=60` to bound a run, or `-help=1` for every
libFuzzer option. A crash writes a reproducer file; rerun the binary
with just that file's path as the argument to debug it.

`.github/workflows/fuzz.yml` runs all four harnesses for a short,
bounded session on every push and pull request against `main`.
