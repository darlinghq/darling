#!/bin/sh
# Usage: sh tests/uninstall.sh SOURCE_DIR
# Runs tools/uninstall on fake installations in a temporary directory. PATH holds
# only the tools the script needs, and stubs for the commands that would reach
# outside of it (sudo, find, ps), so no real installation can be touched.
set -eu

src=$(CDPATH= cd "$1" && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/darling-uninstall.XXXXXX")
case "$work" in
/*/darling-uninstall.*) ;;
*) echo "unsafe temporary directory: $work" >&2; exit 1 ;;
esac
[ -d "$work" ] || exit 1
# as readlink -f reports it, should TMPDIR lead through a link
work=$(CDPATH= cd "$work" && pwd -P)
trap 'rm -rf -- "$work"' 0
trap 'exit 2' HUP INT TERM

tools=$work/tools
mkdir "$tools"
for tool in sh dirname rm rmdir readlink awk tr head sleep timeout which
do
	if path=$(command -v "$tool")
	then
		ln -s "$path" "$tools/$tool"
	fi
done
stub() {
	printf '#!%s\n%s\n' "$tools/sh" "$2" > "$tools/$1"
	chmod 755 "$tools/$1"
}
stub whoami 'echo "$STUB_USER"'
stub ps ':'
stub find 'echo "find $*" >> "$STUB_LOG"'
stub sudo 'printf "<%s>\n" sudo "$@" >> "$STUB_LOG"'

# Everything "make install" puts under the prefix outside libexec/darling
installed='bin/darling
bin/darlingserver
bin/darling-coredump
bin/darpath
bin/darling-appinfo
bin/darling-desktop
lib/binfmt.d/darling.conf
share/darling/binfmt/darling.conf
share/applications/org.darlinghq.Darling.AppBundle.desktop
share/applications/org.darlinghq.Darling.MachOBinary.desktop
share/applications/org.darlinghq.Darling.DiskImageMounter.desktop
share/applications/org.darlinghq.Darling.Finder.desktop
share/applications/org.darlinghq.Darling.SystemPreferences.desktop
share/mime/packages/org.darlinghq.Darling.xml
share/mime/packages/org.darlinghq.Darling.DiskImageMounter.xml'
for size in 16 32 128 256 512
do
	for app in DiskImageMounter Finder
	do
		installed="$installed
share/icons/hicolor/${size}x${size}/apps/org.darlinghq.Darling.$app.png"
	done
done
# Files of others, next to them
kept='bin/other
lib/binfmt.d/other.conf
libexec/other/file
share/applications/other.desktop
share/mime/packages/other.xml
share/icons/hicolor/16x16/apps/other.png'

failures=0
fail() {
	echo "FAIL: $*"
	failures=$((failures + 1))
}

make_file() {
	mkdir -p "$(dirname "$1")"
	echo x > "$1"
	chmod 755 "$1"
}

make_prefix() {
	for file in $installed $kept libexec/darling/usr/bin/tool
	do
		make_file "$1/$file"
	done
	# the installation has links leading out of it
	ln -s "$work/outside" "$1/libexec/darling/link"
}

check_removed() {
	for file in $installed libexec/darling
	do
		[ ! -e "$1/$file" ] || fail "$2: $file is left"
	done
	[ ! -e "$1/share/darling" ] || fail "$2: share/darling is left"
	for file in $kept
	do
		[ -f "$1/$file" ] || fail "$2: $file is gone"
	done
	[ -f "$work/outside/file" ] || fail "$2: a link was followed"
}

destdir=
# run USER NONROOT PATH [ARGUMENT...], from a directory that looks like a prefix
run() {
	user=$1 nonroot=$2 path=$3
	shift 3
	: > "$work/log"
	status=0
	(cd "$work/cwd" && PATH=$path STUB_USER=$user STUB_LOG=$work/log DARLING_NONROOT=$nonroot DARLING_ROOTLESS= DESTDIR=$destdir \
		"$tools/sh" "$src/tools/uninstall" "$@") > "$work/output" 2>&1 || status=$?
}

check_decoy() {
	[ -f "$work/cwd/libexec/darling/file" ] && [ -f "$work/cwd/bin/darling" ] \
		|| fail "$1: files in the current directory are gone"
}

make_file "$work/outside/file"
make_file "$work/cwd/libexec/darling/file"
make_file "$work/cwd/bin/darling"

# as make uninstall calls it: with the prefix, darling not on PATH
make_prefix "$work/arg"
run root '' "$tools" "$work/arg"
[ "$status" = 0 ] || fail "prefix argument: exit status $status"
check_removed "$work/arg" "prefix argument"
check_decoy "prefix argument"
grep -q '^find /lib/modules -name darling-mach.ko -delete$' "$work/log" || fail "root: kernel module not removed"

make_prefix "$work/path"
run me 1 "$work/path/bin:$tools"
[ "$status" = 0 ] || fail "darling on PATH: exit status $status"
check_removed "$work/path" "darling on PATH"
! grep -q . "$work/log" || fail "rootless: ran $(cat "$work/log")"

for argument in '' . relative/prefix "$work/missing"
do
	run root '' "$tools" $argument
	[ "$status" != 0 ] || fail "argument '$argument': succeeded without a prefix"
	grep -q 'Nothing was removed' "$work/output" || fail "argument '$argument': no message"
	check_decoy "argument '$argument'"
done

# refused MESSAGE CASE PREFIX FILE...: it failed, said why and left the files
refused() {
	message=$1 what=$2 prefix=$3
	shift 3
	[ "$status" != 0 ] || fail "$what: succeeded"
	grep -q "$message" "$work/output" || fail "$what: said '$(cat "$work/output")'"
	for file in "$@"
	do
		[ -e "$prefix/$file" ] || fail "$what: $file is gone"
	done
}

# someone's own script called darling, in a prefix without an installation
for file in bin/darling bin/darpath share/darling/binfmt/darling.conf
do
	make_file "$work/wrapper/$file"
done
run root '' "$work/wrapper/bin:$tools"
refused 'Nothing was removed' "wrapper on PATH" "$work/wrapper" bin/darling bin/darpath share/darling/binfmt/darling.conf
run root '' "$tools" "$work/wrapper"
refused 'Nothing was removed' "prefix without Darling" "$work/wrapper" bin/darling bin/darpath share/darling/binfmt/darling.conf

# a link to the launcher of an installation somewhere else
make_prefix "$work/linked"
mkdir -p "$work/links/bin"
ln -s "$work/linked/bin/darling" "$work/links/bin/darling"
run root '' "$work/links/bin:$tools"
[ "$status" = 0 ] || fail "symlink on PATH: exit status $status"
check_removed "$work/linked" "symlink on PATH"

# what an earlier uninstall left behind
make_file "$work/leftover/bin/darlingserver"
run root '' "$tools" "$work/leftover"
[ "$status" = 0 ] && [ ! -e "$work/leftover/bin/darlingserver" ] || fail "leftover darlingserver: not removed"

# make uninstall DESTDIR=... must not touch the installation at the prefix
make_prefix "$work/live"
destdir=$work/stage
run root '' "$tools" "$work/live"
destdir=
refused 'DESTDIR is not supported' DESTDIR "$work/live" $installed libexec/darling

# shutdown-user.sh refuses such a prefix, as it cannot pass it to su
make_prefix "$work/with space"
run root '' "$tools" "$work/with space"
refused 'Unsupported installation prefix' "prefix with a space" "$work/with space" $installed libexec/darling

# without root the script runs itself through sudo, and hands on the prefix it found
make_prefix "$work/sudo"
run me '' "$work/sudo/bin:$tools"
[ "$(cat "$work/log")" = "$(printf '<%s>\n' sudo sh "$src/tools/uninstall" "$work/sudo")" ] ||
	fail "sudo: ran '$(cat "$work/log")'"
[ -f "$work/sudo/bin/darling" ] || fail "sudo: removed files before elevating"

# the prefix reaches sudo as one argument, whatever it contains
hostile="$work/a b; touch injected \$(touch injected)"
make_prefix "$hostile"
run me '' "$tools" "$hostile"
[ "$(cat "$work/log")" = "$(printf '<%s>\n' sudo sh "$src/tools/uninstall" "$hostile")" ] ||
	fail "sudo arguments: ran '$(cat "$work/log")'"
[ ! -e "$work/cwd/injected" ] || fail "sudo arguments: the prefix was run as a command"

# a build with CMAKE_INSTALL_BINDIR: the programs are removed there, what is left in bin too
programs='darling darling-coredump darpath darling-appinfo darling-desktop'
for dir in "$work/two/program" "$work/elsewhere"
do
	make_prefix "$work/two"
	for name in $programs other
	do
		make_file "$dir/$name"
	done
	run root '' "$tools" "$work/two" "$dir"
	[ "$status" = 0 ] || fail "BINDIR $dir: exit status $status"
	check_removed "$work/two" "BINDIR $dir"
	for name in $programs
	do
		[ ! -e "$dir/$name" ] || fail "BINDIR $dir: $name is left"
	done
	[ -f "$dir/other" ] || fail "BINDIR $dir: other is gone"
done

make_prefix "$work/bad"
for argument in '' / . program "$work/bad/bin/../bin" "$work/bad/.."
do
	run root '' "$tools" "$work/bad" "$argument"
	refused 'Nothing was removed' "BINDIR '$argument'" "$work/bad" $installed libexec/darling
done

# the launcher in BINDIR is what shutdown-user.sh is given
make_file "$work/with space/darling"
run root '' "$tools" "$work/bad" "$work/with space"
refused 'Unsupported installation prefix or launcher' "BINDIR with a space" "$work/bad" $installed libexec/darling

run me '' "$tools" "$work/sudo" "$work/sudo/program"
[ "$(cat "$work/log")" = "$(printf '<%s>\n' sudo sh "$src/tools/uninstall" "$work/sudo" "$work/sudo/program")" ] ||
	fail "sudo with BINDIR: ran '$(cat "$work/log")'"

if [ "$failures" != 0 ]
then
	exit 1
fi
echo OK
