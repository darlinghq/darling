#!/usr/bin/env python3
# Validate the document `darling status --json` prints with a real JSON parser: the C test can only
# check the shape of the text it produced, not that a parser reads it. Run by CTest as
#     status-json.py <launcher_status_test>
# which dumps the document on standard output when DARLING_STATUS_TEST_DUMP_JSON is set.
import json
import os
import subprocess
import sys

# The fields a caller switches on, and the values they may hold. A field that disappears or changes
# its spelling breaks a launcher, so the test states them instead of only parsing the document.
ENUMS = {
    ("mode", "selected"): {"root", "rootless", "nonroot", "none"},
    ("mode", "privilege"): {"privileged", "privileged-not-root", "unprivileged"},
    ("prefix", "state"): {"absent", "empty", "initialized", "uninitialized", "inspection-error"},
    ("prefix", "fs_mode", "selected"): {"overlayfs", "fuse-overlayfs", "copy"},
    ("prefix", "fs_mode", "source"): {"DARLING_NOOVERLAYFS", "recorded", "nonroot", "default"},
}

# Fields that hold one of a fixed set or null: a host without a display names no backend, and the
# environment may say nothing at all.
NULLABLE_ENUMS = {
    # Only flatpak says so from inside a sandbox, and a launcher outside one has no sandbox.
    ("sandbox", "type"): {"flatpak"},
    ("session", "display", "backend"): {"x11", "wayland"},
    ("session", "display", "source"): {"DARLING_APPKIT_BACKEND", "WAYLAND_DISPLAY", "DISPLAY"},
}

BOOLEAN_PATHS = [
    ("darling", "setuid"),
    ("host", "userns_allowed"),
    ("host", "apparmor_restricts_userns"),
    ("host", "binfmt_macho_registered"),
    ("host", "muvm"),
    ("host", "fuse_overlayfs"),
    ("host", "bwrap_available"),
    ("sandbox", "runtime"),
    ("sandbox", "multiarch"),
    ("session", "display", "x11"),
    ("session", "display", "wayland"),
    ("session", "pulse", "cookie_exists"),
    ("session", "pipewire", "socket_exists"),
    ("session", "dbus", "socket_exists"),
    ("prefix", "marker", "present"),
    ("prefix", "marker", "readable"),
    ("prefix", "owned_by_user"),
    ("prefix", "writable"),
    ("image", "exists"),
    ("image", "owned_by_user"),
    ("image", "writable"),
    ("container", "running"),
    ("container", "shellspawn_socket_exists"),
]


def lookup(document, path):
    value = document
    for key in path:
        if not isinstance(value, dict) or key not in value:
            return None, False
        value = value[key]
    return value, True


def main():
    if len(sys.argv) != 2:
        print("usage: status-json.py <launcher_status_test>", file=sys.stderr)
        return 2

    environment = dict(os.environ)
    environment["DARLING_STATUS_TEST_DUMP_JSON"] = "1"
    result = subprocess.run([sys.argv[1]], capture_output=True, text=True, env=environment)
    if result.returncode != 0:
        print("the status test failed: %s" % result.stderr.strip(), file=sys.stderr)
        return 1

    try:
        document = json.loads(result.stdout)
    except json.JSONDecodeError as error:
        print("the document is not JSON: %s" % error, file=sys.stderr)
        print(result.stdout, file=sys.stderr)
        return 1

    problems = []
    if document.get("schema") != 1:
        problems.append("schema is %r, not 1" % document.get("schema"))

    for path, allowed in ENUMS.items():
        value, present = lookup(document, path)
        if not present:
            problems.append("%s is missing" % ".".join(path))
        elif value not in allowed:
            problems.append("%s is %r, which is not one of %s" % (".".join(path), value, sorted(allowed)))

    for path, allowed in NULLABLE_ENUMS.items():
        value, present = lookup(document, path)
        if not present:
            problems.append("%s is missing" % ".".join(path))
        elif value is not None and value not in allowed:
            problems.append("%s is %r, which is not one of %s or null"
                            % (".".join(path), value, sorted(allowed)))

    for path in BOOLEAN_PATHS:
        value, present = lookup(document, path)
        if not present:
            problems.append("%s is missing" % ".".join(path))
        elif not isinstance(value, bool):
            problems.append("%s is %r, not a boolean" % (".".join(path), value))

    for path in [("image", "slices"), ("image", "emulators"), ("warnings",)]:
        value, present = lookup(document, path)
        if not present:
            problems.append("%s is missing" % ".".join(path))
        elif not isinstance(value, list) or not all(isinstance(item, str) for item in value):
            problems.append("%s is not a list of strings: %r" % (".".join(path), value))

    for path in [("darling", "branch"), ("darling", "commit"), ("darling", "install_prefix"),
                 ("darling", "libexec"), ("host", "bwrap_path"), ("container", "user"),
                 ("session", "xdg_runtime_dir"), ("session", "pulse", "server"),
                 ("session", "pulse", "runtime_path"), ("session", "pulse", "cookie"),
                 ("session", "pipewire", "remote"), ("session", "pipewire", "socket"),
                 ("session", "dbus", "address"), ("session", "dbus", "socket"),
                 ("prefix", "marker", "created_by")]:
        value, present = lookup(document, path)
        if not present:
            problems.append("%s is missing" % ".".join(path))
        elif value is not None and not isinstance(value, str):
            problems.append("%s is %r, not a string or null" % (".".join(path), value))

    for path in [("prefix", "marker", "schema"), ("prefix", "marker", "created")]:
        value, present = lookup(document, path)
        if not present:
            problems.append("%s is missing" % ".".join(path))
        elif not isinstance(value, int) or isinstance(value, bool):
            problems.append("%s is %r, not a number" % (".".join(path), value))

    container_pid, present = lookup(document, ("container", "pid"))
    if not present:
        problems.append("container.pid is missing")
    elif container_pid is not None and not isinstance(container_pid, int):
        problems.append("container.pid is %r, not a number or null" % (container_pid,))

    if problems:
        for problem in problems:
            print("FAIL: %s" % problem, file=sys.stderr)
        return 1

    print("PASS: the status document parses and carries every field a caller switches on")
    return 0


if __name__ == "__main__":
    sys.exit(main())
