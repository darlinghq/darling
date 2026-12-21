#!/bin/sh
# Export-name parity: [NM=llvm-nm] parity.sh <built libtidy.A.dylib>. Prints missing (in list, not built)
# and extra (built, not in list) counts; exit 0 only when both are zero.
set -eu
lib=$1
here=$(dirname "$0")
${NM:-nm} -gU "$lib" | awk 'NF==3 && $2 ~ /[TDSBt]/ {print $3}' | sort > "${TMPDIR:-.}/tidy.built"
sort "$here/libtidy.A.exports" > "${TMPDIR:-.}/tidy.want"
missing=$(comm -13 "${TMPDIR:-.}/tidy.built" "${TMPDIR:-.}/tidy.want" | tee "${TMPDIR:-.}/tidy.missing" | wc -l)
extra=$(comm -23 "${TMPDIR:-.}/tidy.built" "${TMPDIR:-.}/tidy.want" | tee "${TMPDIR:-.}/tidy.extra" | wc -l)
echo "missing=$missing extra=$extra (lists in ${TMPDIR:-.}/tidy.missing, tidy.extra)"
[ "$missing" -eq 0 ] && [ "$extra" -eq 0 ]
