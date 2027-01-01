#!/usr/bin/env python3
"""Install the in-tree Darling SDK and build overlay into CommandLineTools/SDKs.

Preserves intra-SDK relative symlinks, dereferences external symlinks (so the
installed SDK stays self-contained), skips dangling external symlinks (such as
uninitialized submodules) with a summary warning, excludes requested relative
prefixes from the source tree, normalizes permissions to 0644/0755, and fails
with a non-zero exit status on any real I/O or destination error.
"""

import argparse
import os
import shutil
import stat
import sys


def _is_within_lex(src_path, link_target, src_root):
    if os.path.isabs(link_target):
        return False
    norm_root = os.path.normpath(os.path.abspath(src_root))
    norm_target = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(src_path)), link_target))
    try:
        return os.path.commonpath([norm_target, norm_root]) == norm_root
    except ValueError:
        return False


def _is_excluded(rel_posix, excludes):
    for prefix in excludes:
        if rel_posix == prefix or rel_posix.startswith(prefix + "/"):
            return True
    return False


def _file_mode(src_path):
    st = os.stat(src_path)
    return 0o755 if (st.st_mode & 0o111) else 0o644


def _ensure_dir(dst_path):
    if os.path.islink(dst_path) or (os.path.exists(dst_path) and not os.path.isdir(dst_path)):
        os.unlink(dst_path)
    os.makedirs(dst_path, exist_ok=True)
    os.chmod(dst_path, 0o755)


def _remove_nondir_if_exists(dst_path):
    if os.path.islink(dst_path) or (os.path.exists(dst_path) and not os.path.isdir(dst_path)):
        os.unlink(dst_path)
    elif os.path.isdir(dst_path):
        raise IsADirectoryError(f"cannot replace directory with file or symlink: {dst_path}")


def _copy_file(src_path, dst_path):
    mode = _file_mode(src_path)
    _ensure_dir(os.path.dirname(dst_path))
    _remove_nondir_if_exists(dst_path)
    shutil.copyfile(src_path, dst_path)
    os.chmod(dst_path, mode)


def _place_symlink(link_target, dst_path):
    _ensure_dir(os.path.dirname(dst_path))
    _remove_nondir_if_exists(dst_path)
    os.symlink(link_target, dst_path)


def _record_dangling(rel_posix, link_target, stats):
    stats["dangling"] += 1
    if len(stats["samples"]) < 10:
        stats["samples"].append(f"{rel_posix} -> {link_target}")


def _copy_materialized_tree(src_dir, dst_dir, rel_posix, stats, active_dirs):
    real_dir = os.path.realpath(src_dir)
    st = os.stat(real_dir)
    key = (st.st_dev, st.st_ino)
    if key in active_dirs:
        return
    active_dirs.add(key)
    try:
        _ensure_dir(dst_dir)
        for entry in sorted(os.scandir(src_dir), key=lambda e: e.name):
            child_rel = f"{rel_posix}/{entry.name}" if rel_posix else entry.name
            child_dst = os.path.join(dst_dir, entry.name)
            if entry.is_symlink():
                target = os.readlink(entry.path)
                if not os.path.exists(entry.path):
                    _record_dangling(child_rel, target, stats)
                    continue
                if os.path.isdir(entry.path):
                    _copy_materialized_tree(entry.path, child_dst, child_rel, stats, active_dirs)
                else:
                    _copy_file(entry.path, child_dst)
            elif entry.is_dir(follow_symlinks=False):
                _copy_materialized_tree(entry.path, child_dst, child_rel, stats, active_dirs)
            elif entry.is_file(follow_symlinks=False):
                _copy_file(entry.path, child_dst)
    finally:
        active_dirs.remove(key)


def _install_tree(src_root, dst_root, excludes, stats):
    _ensure_dir(dst_root)

    for dirpath, dirnames, filenames in os.walk(src_root, followlinks=False):
        rel_dir = os.path.relpath(dirpath, src_root)
        rel_dir_posix = "" if rel_dir == "." else rel_dir.replace(os.sep, "/")

        kept_dirs = []
        for dname in sorted(dirnames):
            child_rel = f"{rel_dir_posix}/{dname}" if rel_dir_posix else dname
            if _is_excluded(child_rel, excludes):
                continue
            src_child = os.path.join(dirpath, dname)
            dst_child = os.path.join(dst_root, child_rel)
            if os.path.islink(src_child):
                target = os.readlink(src_child)
                if not os.path.exists(src_child):
                    _record_dangling(child_rel, target, stats)
                elif _is_within_lex(src_child, target, src_root):
                    _place_symlink(target, dst_child)
                else:
                    _copy_materialized_tree(src_child, dst_child, child_rel, stats, set())
                continue
            _ensure_dir(dst_child)
            kept_dirs.append(dname)
        dirnames[:] = kept_dirs

        for fname in sorted(filenames):
            child_rel = f"{rel_dir_posix}/{fname}" if rel_dir_posix else fname
            if _is_excluded(child_rel, excludes):
                continue
            src_child = os.path.join(dirpath, fname)
            dst_child = os.path.join(dst_root, child_rel)
            if os.path.islink(src_child):
                target = os.readlink(src_child)
                if not os.path.exists(src_child):
                    _record_dangling(child_rel, target, stats)
                elif _is_within_lex(src_child, target, src_root):
                    _place_symlink(target, dst_child)
                elif os.path.isdir(src_child):
                    _copy_materialized_tree(src_child, dst_child, child_rel, stats, set())
                else:
                    _copy_file(src_child, dst_child)
            else:
                st = os.lstat(src_child)
                if stat.S_ISREG(st.st_mode):
                    _copy_file(src_child, dst_child)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dst", help="Destination MacOSX.sdk directory")
    parser.add_argument("src", help="Source MacOSX.sdk directory")
    parser.add_argument(
        "--exclude-prefix",
        action="append",
        default=[],
        help="Relative POSIX path prefix to exclude from src (repeatable)",
    )
    parser.add_argument(
        "--overlay",
        action="append",
        default=[],
        help="Overlay SDK directory (e.g. build output) laid over dst if it exists",
    )
    args = parser.parse_args(argv)

    excludes = [p.strip("/") for p in args.exclude_prefix if p.strip("/")]
    stats = {"dangling": 0, "samples": []}

    if not os.path.isdir(args.src):
        print(f"error: source SDK directory does not exist: {args.src}", file=sys.stderr)
        return 1

    _install_tree(args.src, args.dst, excludes, stats)
    for overlay in args.overlay:
        if os.path.isdir(overlay):
            _install_tree(overlay, args.dst, [], stats)

    if stats["dangling"] > 0:
        samples = ", ".join(stats["samples"])
        print(
            f"install-sdk: skipped {stats['dangling']} dangling external symlink(s)"
            f" (sample: {samples})",
            file=sys.stderr,
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
