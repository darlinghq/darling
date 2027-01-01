#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Red proofs for log.sh: each mutant plants one defect in a scratch copy of the tree and log.sh must then FAIL. Usage: mutate_log.sh [NAME...]
# Prints "red NAME" when caught, "GREEN NAME" when not. Exits 1 if any mutant is not red.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; bad=0; ONLY="$*"
mut() { # NAME FILE SED-EXPRESSION [log.sh args...]
	local name=$1 file=$2 expr=$3; shift 3
	if [ -n "$ONLY" ] && [[ " $ONLY " != *" $name "* ]]; then return; fi
	local S; S=$(mktemp -d "${TMPDIR:-/tmp}/mutlog.XXXXXX") || return
	mkdir -p "$S/src/desktop-integration" && cp -R "$D" "$S/src/desktop-integration/darlinghost" && ln -s "$REPO/src/startup" "$S/src/startup"
	local F="$S/src/desktop-integration/darlinghost/$file"
	sed -i '' -e "$expr" "$F"
	if cmp -s "$F" "$D/$file"; then echo "BROKEN $name: the expression changed nothing"; bad=$((bad + 1)); rm -rf "$S"; return; fi
	if "$S/src/desktop-integration/darlinghost/tests/log.sh" "$@" > "$S/out" 2>&1; then echo "GREEN $name"; bad=$((bad + 1)); else echo "red   $name"; fi
	rm -rf "$S"
}
mut writes-directly provider/dh_log.c 's/if (!lg_started || enqueue(l, (size_t)n)) lg_lost++;/put_line(l, (size_t)n);/' --only unit
mut queue-without-limit provider/dh_log.c 's/if (lg_n >= DH_LOG_QUEUE) return -1;//' --only unit
mut flush-does-not-wait provider/dh_log.c 's/while ((lg_n || lg_busy || (pending() \&\& !lg_err)) \&\& lg_started) {/while (0) {/' --only unit
mut guest-lines-unlimited provider/dh_log.c 's/if ((ok = b->tokens >= 1)) b->tokens -= 1;/if ((ok = 1)) b->tokens -= 0;/' --only unit
mut dropped-count-never-comes-alone provider/dh_log.c 's/if ((lg_guest_dropped || lg_policy_dropped) \&\& since >= DH_LOG_REPORT_SEC) report();//' --only unit
mut nonblock-drops-lines provider/dh_log.c 's/if (w == 0 || errno != EAGAIN) return -1;/return -1;/' --only unit
mut control-chars-kept provider/dh_log.c "s/if ((unsigned char)l\\[i\\] < 0x20 || l\\[i\\] == 0x7f) l\\[i\\] = '?';/;/" --only unit
mut lost-before-older-lines provider/dh_log.c 's/if (lg_n || lg_lost) break;/if (lg_n || lg_lost) { if (lg_lost \&\& lg_n) { lg_n = lg_n; } break; }/; s/if (lg_n) { len = lg_len\[lg_head\]; before = lg_before\[lg_head\];/if (lg_lost \&\& lg_n) { before = lg_lost; lg_lost = 0; } if (lg_n) { len = lg_len[lg_head]; if (!before) before = lg_before[lg_head];/' --only unit
mut flush-without-report provider/dh_log.c 's/^	report(); \/\/ the counts/	\/\/ the counts/' --only unit
mut direct-dprintf-in-kind provider/dh_channel.c 's/dh_log("dh-provider: dh_chan_closed on a channel/dprintf(2, "dh-provider: dh_chan_closed on a channel/' --only grep
mut writer-spins-after-error provider/dh_log.c 's/if (lg_n || (lg_lost \&\& !lg_err)) break;/if (lg_n || lg_lost) break;/' --only unit
mut ubsan-overflow provider/dh_log.c 's/lg_len\[i\] = (unsigned short)n;/{ volatile int v = 0x7fffffff; v += (n > 0); } lg_len[i] = (unsigned short)n;/' --asan --only unit
mut direct-fprintf-in-provider provider/dh_provider.c 's/dh_log("dh-provider: up mode/fprintf(stderr, "dh-provider: up mode/' --only grep
mut direct-fprintf-in-kind provider/dh_channel.c 's/dh_log("dh-provider: dh_chan_closed on a channel/fprintf(stderr, "dh-provider: dh_chan_closed on a channel/' --only grep
exit $((bad != 0))
