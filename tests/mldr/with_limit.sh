#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# with_limit.sh SECONDS COMMAND...: runs COMMAND and kills it after SECONDS; says "ended by the time limit" and exits 124 then, else
# exits with the command's own status (128 + n when a signal n killed it). The clock is this parent's: a test cannot replace it
# (a thread in the test that calls _exit can, and a test that sets ITIMER_REAL can replace an alarm of its own), and a broken
# engine can loop in a fault for ever.
limit=$1
shift
exec perl -e 'my $s = shift; my $p = fork; defined $p or exit 126; if (!$p) { exec @ARGV; exit 127 }
	my $late = 0; $SIG{ALRM} = sub { $late = 1; kill "KILL", $p }; alarm $s; 1 while waitpid($p, 0) != $p;
	if ($late) { print STDERR "ended by the time limit ($s s): @ARGV\n"; exit 124 }
	exit($? & 127 ? 128 + ($? & 127) : $? >> 8)' "$limit" "$@"
