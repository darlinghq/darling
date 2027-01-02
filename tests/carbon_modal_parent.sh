#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest test carbon_modal_parent on a headless sway and checks from the client's Wayland debug log (WAYLAND_DEBUG=1, which
# the command must pass to the program) that the modal dialog was made the child (xdg_toplevel.set_parent) of the floating window,
# the window the user works in, so that the compositor keeps it in front of it, and that sway stacks the dialog above the
# floating window (the order of the floating nodes of its tree, bottom first). Usage (WAYLAND_DISPLAY, XDG_RUNTIME_DIR and
# SWAYSOCK name the sway, the container has been started for it):
#   WAYLAND_DEBUG=1 carbon_modal_parent.sh <command that runs carbon_modal_parent>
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
dialog, floating = ids.get("modal-dialog"), ids.get("modal-floating")
if not dialog or not floating:
    print("FAIL: windows missing:", ids); sys.exit(1)
if parent.get(dialog) != floating:
    print("FAIL: the dialog's parent is toplevel", parent.get(dialog), "not the floating window", floating, ids); sys.exit(1)
order = []
def walk(node):
    if node.get("name") in ("modal-dialog", "modal-floating"):
        order.append(node["name"])
    for child in node.get("nodes", []) + node.get("floating_nodes", []):
        walk(child)
walk(json.load(open(sys.argv[2])))
if order != ["modal-floating", "modal-dialog"]:
    print("FAIL: sway stacks the windows (bottom first):", order); sys.exit(1)
print("PASS the dialog is a child of the floating window and above it", ids)
PY
