#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# tests/coreaudio/dhclk.sh [--mutants]: proves src/CoreAudio/CoreAudio/darlinghost/DHClock.h. Makes dhclk_cases.h with dhclk_gen.py,
# builds dhclk_test.c for the host architecture, for the other one (if the host runs it), under ASan+UBSan, and the header as C++,
# and runs them. --mutants: also breaks a scratch copy of the header in several ways and expects the test to fail each time.
# Host program: no Darling needed. Exits 1 if anything failed.
set -uo pipefail
D="$(cd "$(dirname "$0")" && pwd)"; H="$(cd "$D/../../src/CoreAudio/CoreAudio/darlinghost" && pwd)"
W=$(mktemp -d "${TMPDIR:-/tmp}/dhclk.XXXXXX"); trap 'rm -rf "$W"' EXIT
bad=0
step() { if "${@:2}" > "$W/out" 2>&1; then echo "ok   $1: $(tail -1 "$W/out")"; else echo "FAIL $1"; grep -m8 "^FAIL\|rror" "$W/out"; bad=1; fi; }
CF=(-std=gnu11 -O2 -Wall -Wextra -Werror -I"$H" -I"$D" -I"$W")
step "cases from exact fractions" python3 -I "$D/dhclk_gen.py" "$W"
step "header as C++17" bash -c 'echo "#include \"DHClock.h\"" | clang++ -std=c++17 -Wall -Wextra -Werror -I"$1" -x c++ -fsyntax-only -' _ "$H"
build_run() { clang "$@" "$D/dhclk_test.c" -o "$W/t" && "$W/t"; }
for a in arm64 x86_64; do
	arch -"$a" /usr/bin/true 2> /dev/null || { echo "skip $a: this host cannot run it"; continue; }
	step "$a" build_run -arch "$a" "${CF[@]}"
done
step "asan+ubsan" build_run -fsanitize=address,undefined -fno-sanitize-recover=all "${CF[@]}"
if [ "${1:-}" = --mutants ]; then
	mutant() { # name, sed expression
		mkdir -p "$W/m"; sed "$2" "$H/DHClock.h" > "$W/m/DHClock.h"
		cmp -s "$H/DHClock.h" "$W/m/DHClock.h" && { echo "FAIL mutant $1: the edit changed nothing"; bad=1; return; }
		if clang -std=gnu11 -O2 -I"$W/m" -I"$D" -I"$W" "$D/dhclk_test.c" -o "$W/m/t" 2> /dev/null && ! "$W/m/t" > /dev/null; then echo "ok   mutant $1 is caught"
		else echo "FAIL mutant $1 is not caught"; bad=1; fi
	}
	mutant "dropped timebase" 's/uint64_t num = (uint64_t)c->numer \* c->rate, den = (uint64_t)c->denom \* 1000000000u;/uint64_t num = c->rate, den = 1000000000u;/'
	mutant "swapped numer and denom" 's/uint64_t num = (uint64_t)c->numer \* c->rate, den = (uint64_t)c->denom \* 1000000000u;/uint64_t num = (uint64_t)c->denom * c->rate, den = (uint64_t)c->numer * 1000000000u;/'
	mutant "sign error before the snapshot" 's/\*out = before ? (int64_t)((uint64_t)f - q) : (int64_t)((uint64_t)f + q);/*out = (int64_t)((uint64_t)f + q);/'
	mutant "no guest timebase conversion" 's/if (gnumer != numer || gdenom != denom) {/if (0) {/'
	mutant "not started anchored at 0" 's/c->ticks = now;/c->ticks = 0;/'
	mutant "consumed above written accepted" 's/if (c->consumed > written) return -1;//'
	mutant "host time may go back" 's/if (h > \*last) \*last = h;/*last = h;/'
	mutant "sample time may go back" 's/if (v > \*last) \*last = v;/*last = v;/'
	mutant "upper bound off by one" 's/q > (uint64_t)INT64_MAX - (uint64_t)f/q > (uint64_t)INT64_MAX - (uint64_t)f + 1/'
	mutant "lower bound off by one" 's/q > (uint64_t)f - (uint64_t)INT64_MIN/q >= (uint64_t)f - (uint64_t)INT64_MIN/'
	mutant "carry dropped in the round-up" 's/if (up \&\& rem \&\& ++q.lo == 0) q.hi++;/if (up \&\& rem) ++q.lo;/'
	mutant "set writes before its check" 's/if (!rate || !numer/c->frames = f; c->ticks = t; if (!rate || !numer/'
	mutant "mono truncated to 32 bits" 's/if (h > \*last) \*last = h;/if ((uint32_t)h > (uint32_t)*last) *last = (uint32_t)h;/'
	mutant "mono compared as signed" 's/if (h > \*last) \*last = h;/if ((int64_t)h > (int64_t)*last) *last = h;/'
	mutant "read ignores ticks_hi" 's/if (offscreen || ticks_lo || ticks_hi)/if (offscreen || ticks_lo)/'
	mutant "not started keeps the provider's frames" 's/dhclk_set(c, 0, 0, 0, 0, 0, 0, rate/dhclk_set(c, 0, 0, frames_lo, frames_hi, consumed_lo, consumed_hi, rate/'
	mutant "now cut to 32 bits" 's/c->ticks = now;/c->ticks = (uint32_t)now;/'
	mutant "sample mono cut to 32 bits" 's/if (v > \*last) \*last = v;/if (v > *last) *last = (uint32_t)v;/'
	mutant "truncated 32-bit half" 's/return (uint64_t)hi << 32 | lo;/return lo;/'
fi
exit $bad
