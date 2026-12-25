#!/usr/bin/perl
# SPDX-License-Identifier: GPL-3.0-only
# hexfacts.pl < capture-output: facts of a captured bootstrap request (id, descriptor count, key:tag list, "type" value, index of the
# descriptor holding the receiving port). Strict: any byte left unaccounted for is an error.
use strict; use warnings;
my ($hdr, @hex);
while (<STDIN>) { if (/^bits=(\S+) size=(\d+) id=(-?\d+)/) { $hdr = [$1, $2, $3]; } elsif (/^[0-9a-f]{2}( |$)/) { push @hex, /([0-9a-f]{2})/g; } }
die "no header\n" unless $hdr;
my $b = pack("H*", join "", @hex);
die "size mismatch\n" unless length($b) == $hdr->[1];
my $u = sub { unpack("V", substr($b, $_[0], 4)) };
my $nd = $u->(24); my $o = 28 + 12 * $nd;
my ($dom) = grep { $u->(28 + 12 * $_) == $u->(12) } 0 .. $nd - 1; # the client sends our own port back as its domain port
die "bad magic\n" unless $u->($o) == 0x40585043 && $u->($o + 8) == 0xf000;
my $count = $u->($o + 16); my $end = $o + 20 + $u->($o + 12) - 4; $o += 20;
my (@keys, $type);
for (1 .. $count) {
	my $z = index($b, "\0", $o); my $k = substr($b, $o, $z - $o);
	$o = ($z + 1 + 3) & ~3; my $tag = $u->($o); $o += 4;
	my %sz = (0x4000, 8, 0x3000, 8, 0xa000, 16, 0xd000, 0);
	if ($tag == 0x9000) { my $l = $u->($o); $o += 4 + (($l + 3) & ~3); }
	elsif (exists $sz{$tag}) { $type = unpack("Q<", substr($b, $o, 8)) if $k eq "type"; $o += $sz{$tag}; }
	else { die "unknown tag $tag\n"; }
	push @keys, sprintf("%s:%x", $k, $tag);
}
die "dict does not end at the message end\n" unless $o == $end && $end == length($b);
printf "id=%x descs=%d domdesc=%s keys=%s type=%s\n", $hdr->[2] & 0xffffffff, $nd, defined $dom ? $dom : "none", join(",", @keys), defined $type ? $type : "none";
