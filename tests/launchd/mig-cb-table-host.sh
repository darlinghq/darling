#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"
WORK_DIR="$(mktemp -d "${TMPDIR:-/tmp}/launchd-migcb.XXXXXX")"
trap 'rm -rf "$WORK_DIR"' EXIT

SRC="${RUNTIME_SRC:-$ROOT_DIR/src/launchd/src/runtime.c}"

python3 - "$SRC" "$WORK_DIR/runtime.inc" <<'PY'
import re
import sys

src_path, out_path = sys.argv[1], sys.argv[2]
text = open(src_path, "r", encoding="utf-8").read()

funcs = [
    "runtime_add_mport",
    "runtime_remove_mport",
    "launchd_mig_demux",
]

chunks = []
for name in funcs:
    m = re.search(
        rf"^(?:static\s+)?[A-Za-z_][A-Za-z0-9_\s\*]*\b{name}\s*\([^;)]*\)\s*\{{",
        text,
        re.M,
    )
    if not m:
        sys.exit(f"missing required function {name} in {src_path}")
    start = m.start()
    i = m.end() - 1
    depth = 0
    while i < len(text):
        ch = text[i]
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                chunks.append(text[start : i + 1])
                break
        i += 1

    if depth != 0:
        sys.exit(f"unterminated brace for {name} in {src_path}")

open(out_path, "w", encoding="utf-8").write("\n\n".join(chunks) + "\n")
PY

clang -std=c11 \
    -fsanitize=address,undefined -fno-omit-frame-pointer -O1 -g \
    -Wall -Wextra -Werror \
    -DRUNTIME_INC="\"$WORK_DIR/runtime.inc\"" \
    "$SCRIPT_DIR/mig-cb-table-host.c" \
    -o "$WORK_DIR/migcb-san"

"$WORK_DIR/migcb-san"
