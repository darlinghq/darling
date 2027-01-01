#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Host unit test of the launcher's prefix preparation, at -O2, for the arch of the machine running it (run it also as `arch -x86_64 $0` under Rosetta).
# Planted defects are applied to a scratch copy of the source; each must turn the test red. Scratch prefixes are temporary.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/prefix_account"; SRC="$REPO/src/startup/mldr/macos/launcher"
rm -rf "$OUT"; mkdir -p "$OUT"
run() { # SRC_DIR NAME ARCH: builds and runs; output in $OUT/NAME.ARCH.out. 99: did not build
	local scratch; scratch="$(mktemp -d "$OUT/scratch.XXXXXX")"
	clang -arch "$3" -O2 -Wall -Werror -I"$1" -I"$REPO/src/startup/mldr/macos/host" -DPFX_TEST_SEAMS -I"$HERE" "$HERE/prefix_account_unit.c" "$1"/prefix_account.c -o "$OUT/$2.$3" || return 99
	local rc=0
	perl -e 'alarm 60; exec @ARGV' "$OUT/$2.$3" "$scratch" > "$OUT/$2.$3.out" 2>&1 || rc=$?
	# the TSD slot check needs a fresh process that has asked the account database for nothing
	mkdir -p "$scratch/s8"; perl -e 'alarm 60; exec @ARGV' "$OUT/$2.$3" "$scratch/s8" slot8 >> "$OUT/$2.$3.out" 2>&1 || rc=$?
	rm -rf "$scratch"; return $rc
}
for a in "$HOST_ARCH"; do
	echo "== prefix_account $a -O2"
	run "$SRC" good "$a" || { echo "FAIL: unit test ($a)"; cat "$OUT/good.$a.out"; exit 4; }
	echo "  ok: $(grep -c '^ok' "$OUT/good.$a.out") checks"
done
probe() { # NAME FILE SED_EXPR: the test must fail against the source with this planted defect (ONLY=regex runs some)
	[[ -z "${ONLY:-}" || $1 =~ $ONLY ]] || return 0
	local d="$OUT/mut_$1"; rm -rf "$d"; mkdir -p "$d"; cp "$SRC"/* "$d/"
	sed -i '' -e "$3" "$d/$2"
	cmp -s "$SRC/$2" "$d/$2" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	local rc=0; run "$d" "m_$1" "$HOST_ARCH" || rc=$?
	[ "$rc" != 99 ] || { echo "FAIL: probe $1 did not build"; exit 6; }
	[ "$rc" != 0 ] || { echo "FAIL: probe $1 was not caught"; exit 6; }
	# a catch is a named FAIL line of the test; the time limit (exit 142 or 124, or the test's own TIMEOUT line) or a crash is not one
	local o="$OUT/m_$1.$HOST_ARCH.out"
	if ! grep -q '^FAIL: line' "$o"; then
		if [ "$rc" = 142 ] || [ "$rc" = 124 ] || grep -q '^TIMEOUT' "$o"; then echo "FAIL: probe $1 ended by the time limit, not caught (exit $rc)"; exit 6; fi
		echo "FAIL: probe $1 ended without a FAIL line, not caught (exit $rc)"; exit 6
	fi
	echo "  ok: probe $1 caught ($(grep -m1 '^FAIL: line' "$o"))"
}
echo "== planted defects (each must be caught)"
probe follow prefix_account.c 's/O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600/O_EXCL | O_CLOEXEC, 0600/;s/linkat(dir, tmp, dir, name, 0) == 0 || errno == EEXIST/renameat(dir, tmp, dir, name) == 0/'
probe dirfollow prefix_account.c 's/O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);$/O_DIRECTORY | O_CLOEXEC);/'
probe colon prefix_account.c 's|":\\n\\r/"|"\\n\\r/"|'
probe gecos prefix_account.c "s/name\[i\] == ':' || //"
probe mode prefix_account.c 's/fchmod(fd, 0644)/fchmod(fd, 0600)/'
probe noexcl prefix_account.c 's/ || errno == EEXIST//'
probe resolvtarget prefix_account.c 's|"/Volumes/SystemRoot/private/var/run/resolv.conf" }|"/private/var/run/resolv.conf" }|'
probe resolvrel prefix_account.c 's|"../var/run/resolv.conf"|"/private/var/run/resolv.conf"|'
probe envsocket launchd_env.h 's/launchd_env_name_is(e, LAUNCHD_ENV_SOCKET)/0/'
probe envfd launchd_env.h 's/launchd_env_name_is(e, LAUNCHD_ENV_FD)/0/'
probe envsystem launchd_env.h 's/launchd_env_name_is(e, LAUNCHD_ENV_USE_SYSTEM)/0/'
probe envsudo launchd_env.h 's/launchd_env_name_is(e, LAUNCHD_ENV_SUDO)/0/'
probe readlate prefix_account.c 's/^\tstruct pfx_account acct;$/\tstruct pfx_account acct = { "tester", NULL, 501, 20 };/;s/if (ops->read_account(&acct, ops->ctx) != 0) {/if (0) {/;s/^\treturn ops->handoff(ops->ctx);/\tint hr = ops->handoff(ops->ctx); ops->read_account(\&acct, ops->ctx); return hr;/'
probe scrublate prefix_account.c 's/^\tpfx_scrub_env();$//;s/^\treturn ops->handoff(ops->ctx);/\tint hr = ops->handoff(ops->ctx); pfx_scrub_env(); return hr;/'
probe directlookup prefix_account.c 's/read_via_child(&w) != 0/lookup(\&w) != 0/;s/^static int read_via_child/__attribute__((unused)) static int read_via_child/'
probe eexist prefix_account.c 's/PFX_MKDIRAT(fd, c, 0755) == 0 || errno == EEXIST/PFX_MKDIRAT(fd, c, 0755) == 0/'
probe tmptrust prefix_account.c 's/O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600/O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600/'
probe tmpnoretry prefix_account.c 's/attempt < 16/attempt < 1/'
probe statusread prefix_account.c 's/return got == sizeof \*w ? 0 : -1;/return got == sizeof *w \&\& WEXITSTATUS(status) == 0 ? 0 : -1;/'
probe lenignored prefix_account.c 's/return got == sizeof \*w ? 0 : -1;/return 0;/'
probe waitnoretry prefix_account.c 's/< 0 \&\& errno == EINTR) {}/< 0 \&\& 0) {}/'
probe noreap prefix_account.c 's/^\twhile (PFX_WAITPID.*$/\t(void) status;/'
probe readnoretry prefix_account.c 's/if (n < 0 \&\& errno == EINTR) continue;//'
probe rdleak prefix_account.c 's/^\tclose(fds\[0\]);$//'
probe wrleak prefix_account.c 's/^\tclose(fds\[1\]);$//'
probe gidfromuid prefix_account.c 's/w->gid = res->pw_gid/w->gid = res->pw_uid/'
probe gecosdropped prefix_account.c 's/^\tif (res->pw_gecos) strncpy.*$//'
probe namecut prefix_account.c 's/if (strlen(res->pw_name) >= sizeof w->name) return -1;//;s/strcpy(w->name, res->pw_name)/memcpy(w->name, res->pw_name, 256)/'
probe readalways prefix_account.c 's/const char \*missing = pfx_missing_account_file(prefix);/const char *missing = "passwd";/'
probe goon prefix_account.c 's/^\t\t\treturn -1;$//'
probe missingwrong prefix_account.c 's/if (etc < 0 || fstatat(etc, names\[i\], &st, AT_SYMLINK_NOFOLLOW) != 0) missing = names\[i\];/{ (void) st; if (etc < 0) missing = names[i]; }/'
probe groupdev prefix_account.c 's/{ "_developer", 204, "", 1 }/{ "_developer", 204, "", 0 }/'
probe groupkmem prefix_account.c 's/{ "kmem", 2, "root", 0 }/{ "kmem", 3, "root", 0 }/'
probe dirmode prefix_account.c 's/PFX_MKDIRAT(fd, c, 0755)/PFX_MKDIRAT(fd, c, 0700)/'
probe signeduid prefix_account.c 's/"%s:\*:%u:%u:%s:\/Users/"%s:*:%d:%u:%s:\/Users/'
probe shortwrite prefix_account.c 's/PFX_WRITE(fd, content, len) == (ssize_t) len/PFX_WRITE(fd, content, len) >= 0/'
probe stopfirst prefix_account.c 's/\t\t\trc = -1;/\t\t\t{ rc = -1; break; }/'
probe inplace prefix_account.c 's/tmp, sizeof tmp, ".%s.%08x", name, (unsigned) PFX_RAND32()/tmp, sizeof tmp, "%s%.0s", name, ""/;s/^\tunlinkat(dir, tmp, 0);$//'
probe writefailstops prefix_account.c 's/if (pfx_write_account_files(prefix, &acct) != 0) fprintf(stderr, "launcher: account files not written in the prefix\\n");/if (pfx_write_account_files(prefix, \&acct) != 0) return -1;/'
probe guestprefix launchd_env.h 's/^\twhile (e\[0\]/\tif (e[0]/'
probe scrubbyprefix launchd_env.h 's/return \*e == .=.;/return 1;/'
probe scrubcomplete prefix_account.c 's/^\tpfx_scrub_env();$/\tif (missing) pfx_scrub_env();/'
probe racefollow prefix_account.c 's/^\t\t\tnext = openat(fd, c, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);/\t\t\tnext = openat(fd, c, O_RDONLY | O_DIRECTORY | O_CLOEXEC);/'
probe scrubskip prefix_account.c 's/if (!launchd_env_entry_is_scrubbed(&e)) \*out++ = \*env;/if (!launchd_env_entry_is_scrubbed(\&e)) *out++ = *env; else if (env[1]) env++;/'
probe scrubfirstonly prefix_account.c 's/^\tchar \*\*env = \*_NSGetEnviron(), \*\*out = env;/\tint done = 0; char **env = *_NSGetEnviron(), **out = env;/;s/if (!launchd_env_entry_is_scrubbed(&e)) \*out++ = \*env;/if (done || !launchd_env_entry_is_scrubbed(\&e) || (done = 1, 0)) *out++ = *env;/'
probe linksonlymissing prefix_account.c 's/^\tif (pfx_write_resolv_links(prefix) != 0)/\tif (missing \&\& pfx_write_resolv_links(prefix) != 0)/'
probe missingfdleak prefix_account.c 's/if (all\[fd\] >= 0) close(all\[fd\]);/(void) all[fd];/'
probe tmpdelete prefix_account.c 's/^\t\tfd = openat(dir, tmp, O_WRONLY/\t\tunlinkat(dir, tmp, 0); fd = openat(dir, tmp, O_WRONLY/'
echo "prefix_account_unit OK"
