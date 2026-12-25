#!/bin/sh
# Test of ctest-summary.sh, on a small ctest project of its own.
# Usage: ctest-summary-test.sh ctest
tool=$(cd "$(dirname "$0")" && pwd)/ctest-summary.sh
PATH=$(dirname "$1"):$PATH
tmp=$(mktemp -d) || exit 1
trap 'rm -rf "$tmp"' EXIT
cd "$tmp" || exit 1

cat >CTestTestfile.cmake <<'END'
add_test(good true)
add_test(bad false)
add_test(fixed true)
END
printf '# known\nbad\nfixed\n' >list
printf '| test | since |\n|---|---|\n| bad | today |\n| some vector tests | then |\n' >table
failures=0

expect() { # status, pattern, arguments of the tool
	want=$1 pattern=$2
	shift 2
	sh "$tool" "$@" >out 2>&1
	got=$?
	if [ $got != "$want" ] || ! grep -q "$pattern" out; then
		echo "FAIL: $*: status $got (expected $want), expected '$pattern' in:"
		cat out
		failures=1
	fi
}

expect 1 '^NEW FAILURE: bad' /dev/null --
expect 0 '^known failure: bad' list --
expect 0 '^passes now, remove from the list: fixed' list --
expect 0 '^known failure: bad' table --
expect 0 'tests passed' /dev/null -- -R good
"$1" >log 2>&1
expect 0 '^known failure: bad' list log
head -n 3 log >partial
expect 2 'did not finish' list partial
expect 2 usage list
exit $failures
