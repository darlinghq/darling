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
mut writes-directly provider/dh_log.c 's/^	pthread_mutex_lock(&lg_mu);\n	start_writer();//; s/^	if (!lg_started || lg_n >= DH_LOG_QUEUE) lg_lost++;/	put_line(l, (size_t)n); if (0) lg_lost++;/' --only unit
mut queue-without-limit provider/dh_log.c 's/if (!lg_started || lg_n >= DH_LOG_QUEUE) lg_lost++;/if (!lg_started) lg_lost++;/' --only unit
mut flush-does-not-wait provider/dh_log.c 's/while ((lg_n || lg_busy) \&\& lg_started)/while (0)/' --only unit
mut guest-lines-unlimited provider/dh_log.c 's/if ((ok = b->tokens >= 1)) b->tokens -= 1;/if ((ok = 1)) b->tokens -= 0;/' --only unit
mut dropped-only-with-next-line provider/dh_log.c 's/if (lost) snprintf/if (0 \&\& lost) snprintf/; s/if (g) snprintf/if (g \&\& lg_n) snprintf/' --only unit
mut direct-fprintf-in-provider provider/dh_provider.c 's/dh_log("dh-provider: up mode/fprintf(stderr, "dh-provider: up mode/' --only grep
mut direct-fprintf-in-kind provider/dh_channel.c 's/dh_log("dh-provider: dh_chan_closed on a channel/fprintf(stderr, "dh-provider: dh_chan_closed on a channel/' --only grep
exit $((bad != 0))
