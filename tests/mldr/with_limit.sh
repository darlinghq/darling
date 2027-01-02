#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# with_limit.sh SECONDS COMMAND...: runs COMMAND in a process group of its own and kills the whole group after SECONDS; says
# "ended by the time limit" and exits 124 then, else exits with the command's own status (128 + n when a signal n killed it). TERM and
# INT sent to this script go to the group. The clock is this parent's: a test cannot replace it, and a broken engine can loop in a
# fault for ever; a child that the test started does not outlive it.
limit=$1
shift
exec perl -e 'use POSIX qw(setpgid); my $s = shift; my $p = fork; defined $p or exit 126;
	if (!$p) { setpgid(0, 0); exec @ARGV; exit 127 }
	setpgid($p, $p);
	my $late = 0;
	$SIG{ALRM} = sub { $late = 1; kill "KILL", -$p };
	for my $sig (qw(TERM INT)) { $SIG{$sig} = sub { kill $sig, -$p } }
	alarm $s;
	my $r; do { $r = waitpid($p, 0) } while ($r != $p && $r != -1 || ($r == -1 && $!{EINTR}));
	kill "KILL", -$p;
	if ($late) { print STDERR "ended by the time limit ($s s): @ARGV\n"; exit 124 }
	exit($? & 127 ? 128 + ($? & 127) : $? >> 8)' "$limit" "$@"
