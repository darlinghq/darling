#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest test carbon_floating_over_documents on a headless sway and checks from the client's Wayland debug log
# (WAYLAND_DEBUG=1, which the command must pass to the program) that no document window was made the child of the floating
# window, and that sway stacks the floating window above the documents (the order of the floating nodes of its tree, bottom
# first). Usage (WAYLAND_DISPLAY, XDG_RUNTIME_DIR and SWAYSOCK name the sway, the container has been started for it):
#   WAYLAND_DEBUG=1 carbon_floating_over_documents.sh <command that runs carbon_floating_over_documents>
set -u
work=$(mktemp -d)
out=$work/out
"$@" > "$out" 2>&1 < /dev/null &
pid=$!
trap 'kill $pid 2>/dev/null; rm -rf "$work"' EXIT
for _ in $(seq 300); do grep -q '^READY' "$out" && break; sleep 0.2; done
grep -q '^READY' "$out" || { echo "FAIL: the test never became ready"; cat "$out"; exit 1; }
sleep 2
swaymsg -t get_tree > "$work/tree"
python3 -I - "$out" "$work/tree" <<'PY'
import json, re, sys
ids, parent = {}, {}
for line in open(sys.argv[1], errors="replace"):
    m = re.search(r'-> xdg_toplevel#(\d+)\.set_title\("([^"]*)"\)', line)
    if m:
        ids[m.group(2)] = m.group(1)
    m = re.search(r'-> xdg_toplevel#(\d+)\.set_parent\((nil|xdg_toplevel#(\d+))\)', line)
    if m:
        parent[m.group(1)] = m.group(3)
names = ("floating-tools", "floating-first", "floating-second")
# The second document belongs to the first one, so it may be shown as part of it rather than as a toplevel of its own
if "floating-tools" not in ids or "floating-first" not in ids:
    print("FAIL: windows missing:", ids); sys.exit(1)
for name in names[1:]:
    if name in ids and parent.get(ids[name]) == ids["floating-tools"]:
        print("FAIL:", name, "is a child of the floating window", ids); sys.exit(1)
order = []
def walk(node):
    if node.get("name") in names:
        order.append(node["name"])
    for child in node.get("nodes", []) + node.get("floating_nodes", []):
        walk(child)
walk(json.load(open(sys.argv[2])))
if "floating-first" not in order or order[-1] != "floating-tools":
    print("FAIL: sway stacks the windows (bottom first):", order); sys.exit(1)
print("PASS the floating window is above the documents", order)
PY
