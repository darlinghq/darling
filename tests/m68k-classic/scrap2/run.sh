# Copyright (C) 2026 Lubos Dolezel
set -eu
here=$(dirname "$(realpath "$0")")
out=$(realpath -m "$1")
mkdir -p "$out"
out=$(mktemp -d "$out/run.XXXXXX")
sh "$here/build.sh" "$out"
cd "$out"
printf 'Caf\303\251\r\nA' > copy.in
darling shell /usr/bin/pbcopy < copy.in
darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp "/Volumes/SystemRoot$out/scrap2"
darling shell /usr/bin/pbpaste > paste.out
python3 -B -I - <<'PY'
from pathlib import Path
import struct
magic, size, before, again, nil_length, handle_length, text, step, offset = struct.unpack(
    ">4siHHii6sHi", Path("SCP2.result").read_bytes()
)
assert magic == b"SCP2" and offset == 0
assert size == nil_length == handle_length == 6, (size, nil_length, handle_length)
assert text == b"Caf\x8e\rA", text
assert before == again and step == 1, (before, again, step)
assert Path("paste.out").read_bytes() == b"caf\xc3\xa9\nnext"
print("PASS: classic foreign scrap")
PY
