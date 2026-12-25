#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Build-gap probe for pinned darling-libdispatch, darling-objc4, and darling-corefoundation
# against our private arm64 libSystem/libc++abi/libc++.1 headers at -O2 (zero .sdk/ headers, no linking).
import argparse
import concurrent.futures
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile

MISSING_HDR_RE = re.compile(r"fatal error:\s+'([^']+)'\s+file not found")
INCLUDE_RE = re.compile(r'^\s*#\s*(?:include|import)\s*([<"])([^>"]+)[>"]', re.M)

CROSS_LIB_PREFIXES = ("objc/", "dispatch/", "CoreFoundation/", "Foundation/", "unicode/", "corecrypto/", "CF", "NS")
DARWIN_PRIVATE_PREFIXES = (
    "mach/", "mach-o/", "os/", "os_base", "pthread/", "malloc/", "libkern/", "kern/",
    "sys/kdebug", "sys/guarded", "sys/ulock", "sys/workq", "sys/qos", "sys/event.h",
    "sys/kevent", "sys/ptrace", "sys/sysctl", "sys/csr", "sys/fsgetpath", "sys/clonefile",
    "sys/attr", "sys/codesign", "sys/persona", "sys/reason", "sys/commpage", "sys/proc",
    "sys/vm", "sys/random", "sys/xattr", "sys/mount", "sys/param", "sys/fileport",
    "sys/cdefs", "xpc/", "bsm/", "machine/", "arm/", "i386/", "TargetConditionals",
    "Availability", "AssertMacros", "Block", "_simple", "_libkernel", "_pthread",
    "vproc", "launch", "bootstrap", "servers/", "sandbox", "CrashReporter", "notify",
    "asl", "dyld", "crt_externs", "copyfile", "membership", "execinfo", "gethostuuid",
    "System/", "architecture/", "platform/", "private/", "quarantine", "security/",
    "Security/", "IOKit/", "OpenDirectory/", "CoreServices/",
)
LINUX_ONLY_SYS = {"sys/epoll.h", "sys/eventfd.h", "sys/signalfd.h", "sys/timerfd.h", "sys/sysmacros.h"}
POSIX_C_NAMES = {
    "arpa/inet.h", "assert.h", "ctype.h", "dirent.h", "dlfcn.h", "errno.h", "fcntl.h", "fenv.h",
    "float.h", "fnmatch.h", "getopt.h", "glob.h", "grp.h", "iconv.h", "ifaddrs.h", "inttypes.h",
    "langinfo.h", "libgen.h", "limits.h", "locale.h", "math.h", "net/if.h", "netdb.h",
    "netinet/in.h", "netinet/tcp.h", "nl_types.h", "paths.h", "poll.h", "pthread.h", "pwd.h",
    "regex.h", "sched.h", "semaphore.h", "setjmp.h", "signal.h", "spawn.h", "stdarg.h",
    "stdatomic.h", "stdbool.h", "stddef.h", "stdint.h", "stdio.h", "stdlib.h", "string.h",
    "strings.h", "sys/fcntl.h", "sys/file.h", "sys/ioctl.h", "sys/ipc.h", "sys/mman.h",
    "sys/poll.h", "sys/resource.h", "sys/select.h", "sys/shm.h", "sys/socket.h", "sys/stat.h",
    "sys/statvfs.h", "sys/time.h", "sys/times.h", "sys/types.h", "sys/uio.h", "sys/un.h",
    "sys/utsname.h", "sys/wait.h", "sysexits.h", "syslog.h", "termios.h", "time.h",
    "ucontext.h", "unistd.h", "utime.h", "wchar.h", "wctype.h", "xlocale.h",
}


def classify_header(hdr: str) -> str:
    if hdr in LINUX_ONLY_SYS:
        return "other"
    if hdr in POSIX_C_NAMES:
        return "posix_c"
    if hdr.startswith(DARWIN_PRIVATE_PREFIXES):
        return "darwin_private"
    if hdr.startswith(CROSS_LIB_PREFIXES):
        return "cross_lib"
    if hdr.startswith("sys/"):
        return "posix_c"
    return "other"


def detect_licence(repo_dir: pathlib.Path) -> tuple[str, bool, str]:
    apple_lic = repo_dir / "APPLE_LICENSE"
    if apple_lic.is_file():
        head = apple_lic.read_text(errors="replace")[:500]
        if "APPLE PUBLIC SOURCE LICENSE" in head and "Version 2.0" in head:
            return ("APSL-2.0", True, "owner/legal gate: linking APSL-2.0 dylib into GPL-3.0 process is unresolved")
    lic = repo_dir / "LICENSE"
    if lic.is_file():
        head = lic.read_text(errors="replace")[:500]
        if "Apache License" in head and "Version 2.0" in head:
            return ("Apache-2.0", False, "permissive (GPL-3.0 compatible); headers/deps decide buildability")
    return ("unknown", True, "unrecognized licence file")


def parse_cmake_list(cmake_path: pathlib.Path, var_name: str) -> tuple[list[str], list[str]]:
    cleaned = "\n".join(line.split("#", 1)[0] for line in cmake_path.read_text().splitlines())
    m = re.search(rf"set\(\s*{re.escape(var_name)}\s+(.*?)\)", cleaned, re.S)
    if not m:
        raise ValueError(f"CMake variable {var_name} not found in {cmake_path}")
    items, skipped, seen = [], [], set()
    for tok in m.group(1).split():
        tok = tok.strip('"')
        if not tok:
            continue
        if "${" in tok:
            skipped.append(tok)
            continue
        if tok not in seen:
            seen.add(tok)
            items.append(tok)
    return items, skipped


def scan_dep_leaks(dep_file: pathlib.Path, sdk_path: str) -> list[str]:
    if not dep_file.is_file():
        return []
    text = dep_file.read_text(errors="replace").replace("\\\r\n", " ").replace("\\\n", " ")
    # Drop the Make rule target before the first unescaped colon.
    m = re.search(r"(?<!\\):", text)
    if m:
        text = text[m.end():]
    sdk_low = sdk_path.lower().rstrip("/") if sdk_path else ""
    leaks = []
    for raw in re.split(r"(?<!\\)\s+", text.strip()):
        if not raw:
            continue
        tok = re.sub(r"\\([ #:\t])", r"\1", raw)
        low = tok.lower()
        if ".sdk/" in low or (sdk_low and (low == sdk_low or low.startswith(sdk_low + "/"))):
            leaks.append(tok)
    return sorted(set(leaks))


def read_exports(repo: pathlib.Path, cxx_out: pathlib.Path) -> set[str]:
    tbd = repo / "src/startup/mldr/macos/libsystem/libSystem.tbd"
    tbd_py = repo / "src/startup/mldr/macos/libsystem/tbd_symbols.py"
    syms = set(
        s.strip()
        for s in subprocess.check_output(["python3", "-I", str(tbd_py), str(tbd)], text=True).splitlines()
        if s.strip()
    )
    for dylib in ("libc++abi.dylib", "libc++.1.dylib"):
        p = cxx_out / dylib
        if not p.is_file():
            raise FileNotFoundError(f"missing required runtime dylib: {p}")
        out = subprocess.check_output(["nm", "-gU", str(p)], text=True)
        for line in out.splitlines():
            parts = line.split()
            if parts:
                syms.add(parts[-1])
    return syms


def probe_one(args_tuple):
    src, obj, dep, cmd, sdk_path = args_tuple
    obj.parent.mkdir(parents=True, exist_ok=True)
    for p in (obj, dep):
        if p.exists() or p.is_symlink():
            p.unlink()
    proc = subprocess.run(cmd, capture_output=True, text=True)
    if proc.returncode == 0 and not dep.is_file():
        return (src, "sdk_leak", [], [f"missing dep file {dep.name} after compile"], [])
    leaks = scan_dep_leaks(dep, sdk_path)
    if leaks:
        return (src, "sdk_leak", [], leaks, [])
    if proc.returncode == 0 and obj.is_file():
        nm = subprocess.run(["nm", "-u", str(obj)], capture_output=True, text=True)
        if nm.returncode != 0:
            raise RuntimeError(f"nm -u failed for {obj}: {nm.stderr.strip()}")
        undefs = [ln.split()[-1] for ln in nm.stdout.splitlines() if ln.strip()]
        return (src, "ok", [], [], undefs)
    return (src, "fail", sorted(set(MISSING_HDR_RE.findall(proc.stderr))), [], [])


def scan_missing_includes(repo_dir: pathlib.Path, srcs: list[str], search_dirs: list[pathlib.Path]) -> dict:
    repo_root = repo_dir.resolve()
    missing: dict[str, int] = {}
    samples: dict[str, str] = {}
    seen_files: set[pathlib.Path] = set()
    queue: list[tuple[pathlib.Path, str]] = [(repo_dir / s, s) for s in srcs if (repo_dir / s).is_file()]
    while queue:
        fpath, origin = queue.pop()
        if not fpath.is_file():
            continue
        rp = fpath.resolve()
        if rp in seen_files or not rp.is_relative_to(repo_root):
            continue
        seen_files.add(rp)
        for kind, hdr in INCLUDE_RE.findall(fpath.read_text(errors="replace")):
            if kind == '"' and (fpath.parent / hdr).is_file():
                trp = (fpath.parent / hdr).resolve()
                if trp.is_relative_to(repo_root):
                    queue.append((trp, origin))
                continue
            found = next((d / hdr for d in search_dirs if (d / hdr).is_file()), None)
            if found is not None:
                frp = found.resolve()
                if frp.is_relative_to(repo_root):
                    queue.append((frp, origin))
                continue
            samples.setdefault(hdr, origin)
            missing[hdr] = missing.get(hdr, 0) + 1
    by_cat: dict[str, list[dict]] = {"posix_c": [], "darwin_private": [], "cross_lib": [], "other": []}
    for h, cnt in sorted(missing.items(), key=lambda kv: (-kv[1], kv[0])):
        by_cat[classify_header(h)].append({"header": h, "refs": cnt, "sample": samples[h]})
    return {"count": len(missing), "by_category": by_cat}


def count_dangling_symlinks(repo_dir: pathlib.Path) -> tuple[int, int]:
    total = inc = 0
    for root, dirs, files in os.walk(repo_dir):
        if ".git" in dirs:
            dirs.remove(".git")
        for name in files + dirs:
            p = pathlib.Path(root) / name
            if p.is_symlink() and not p.exists():
                total += 1
                if p.is_relative_to(repo_dir / "include"):
                    inc += 1
    return total, inc


def probe_library(name: str, repo_dir: pathlib.Path, srcs: list[str], skipped_gen: list[str],
                  base_flags: list[str], per_file_flags, base_includes: list[str],
                  static_dirs: list[pathlib.Path], out_dir: pathlib.Path,
                  avail_syms: set[str], sdk_path: str, jobs: int) -> dict:
    lic, owner_gated, gate_reason = detect_licence(repo_dir)
    lib_out = out_dir / name
    lib_out.mkdir(parents=True, exist_ok=True)
    tasks, skipped_missing = [], []
    for rel in srcs:
        src = repo_dir / rel
        if not src.is_file():
            skipped_missing.append(rel)
            continue
        safe = rel.replace("/", "__")
        obj, dep = lib_out / f"{safe}.o", lib_out / f"{safe}.d"
        cmd = [
            "clang", "-arch", "arm64", "-mmacosx-version-min=11.0", "-O2", "-fPIC", "-w",
            "-nostdinc", "-nostdinc++",
        ] + base_flags + per_file_flags(rel) + base_includes + ["-MD", "-MF", str(dep), "-c", str(src), "-o", str(obj)]
        tasks.append((rel, obj, dep, cmd, sdk_path))

    compiled = failed = 0
    leaks, missing_syms = [], set()
    hdr_counts: dict[str, int] = {}
    first_samples: dict[str, str] = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as ex:
        for rel, status, hdrs, src_leaks, undefs in ex.map(probe_one, tasks):
            if status == "sdk_leak":
                leaks.extend(f"{rel}: {l}" for l in src_leaks)
            elif status == "ok":
                compiled += 1
                missing_syms.update(u for u in undefs if u not in avail_syms)
            else:
                failed += 1
                for h in hdrs:
                    hdr_counts[h] = hdr_counts.get(h, 0) + 1
                    first_samples.setdefault(h, rel)

    by_cat: dict[str, list[dict]] = {"posix_c": [], "darwin_private": [], "cross_lib": [], "other": []}
    for h, cnt in sorted(hdr_counts.items(), key=lambda kv: (-kv[1], kv[0])):
        by_cat[classify_header(h)].append({"header": h, "files": cnt, "sample": first_samples[h]})
    dangling_total, dangling_inc = count_dangling_symlinks(repo_dir)
    static_gap = scan_missing_includes(repo_dir, srcs, static_dirs)
    sha = subprocess.check_output(["git", "-C", str(repo_dir), "rev-parse", "HEAD"], text=True).strip()
    return {
        "name": name, "sha": sha, "licence": lic, "owner_gated": owner_gated, "gate_reason": gate_reason,
        "total_sources": len(tasks), "skipped_missing": skipped_missing, "skipped_generated": skipped_gen,
        "dangling_symlinks_total": dangling_total, "dangling_include_symlinks": dangling_inc,
        "compiled_ok": compiled, "failed": failed, "sdk_leaks": leaks,
        "missing_headers_count": len(hdr_counts), "missing_headers_by_category": by_cat,
        "static_missing_includes_count": static_gap["count"],
        "static_missing_includes_by_category": static_gap["by_category"],
        "missing_symbols_from_compiled": sorted(missing_syms),
    }


def run_self_test(sdk_path: str) -> None:
    with tempfile.TemporaryDirectory(prefix="userland-probe-selftest-") as td:
        d = pathlib.Path(td)
        tu = d / "miss.c"
        tu.write_text('#include "userland_probe_missing_xyz.h"\nint f(void) { return 0; }\n')
        obj, dep = d / "miss.o", d / "miss.d"
        cmd = ["clang", "-arch", "arm64", "-O2", "-nostdinc", "-MD", "-MF", str(dep), "-c", str(tu), "-o", str(obj)]
        _, status, hdrs, leaks, _ = probe_one(("miss.c", obj, dep, cmd, sdk_path))
        assert status == "fail" and "userland_probe_missing_xyz.h" in hdrs and not leaks, (status, hdrs, leaks)
        fake = d / "fake.d"
        fake.write_text("fake.o: fake.c ../Test.sdk/usr/include/stdio.h /opt/Test.SDK/a.h /my\\ prefix/usr/include/b.h\n")
        got = scan_dep_leaks(fake, "/my prefix")
        assert len(got) == 3, got
    print("self-test OK (missing-header, relative .sdk/, .SDK/, and escaped-space sdk_path detectors caught probes)")


def get_sdk_path() -> str:
    proc = subprocess.run(["xcrun", "--sdk", "macosx", "--show-sdk-path"], capture_output=True, text=True)
    if proc.returncode != 0 or not proc.stdout.strip():
        raise RuntimeError(f"xcrun failed to locate macOS SDK path: {proc.stderr.strip()}")
    return proc.stdout.strip().rstrip("/")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", type=pathlib.Path)
    ap.add_argument("--ext", type=pathlib.Path)
    ap.add_argument("--cxx-out", type=pathlib.Path)
    ap.add_argument("--out", type=pathlib.Path)
    ap.add_argument("--jobs", type=int, default=max(2, min(8, os.cpu_count() or 4)))
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()

    sdk_path = get_sdk_path()
    if args.self_test:
        run_self_test(sdk_path)
        return 0
    if not (args.repo and args.ext and args.cxx_out and args.out):
        ap.error("--repo, --ext, --cxx-out, and --out are required unless --self-test")

    res_dir = subprocess.check_output(["clang", "-print-resource-dir"], text=True).strip() + "/include"
    ls_inc = args.repo / "src/startup/mldr/macos/libsystem/libc/include"
    libcxx_here = args.repo / "src/startup/mldr/macos/libcxx"
    cxx_ext = pathlib.Path(os.environ.get("CXX_EXT", str(args.repo / "build-macos/dyld/ext")))
    for req in (cxx_ext / "libcxx/include", cxx_ext / "libcxxabi/include"):
        if not req.is_dir():
            raise FileNotFoundError(f"missing required C++ header dir: {req}")
    base_inc = ["-isystem", str(ls_inc), "-isystem", str(res_dir)]
    cxx_inc = ["-isystem", str(libcxx_here), "-isystem", str(cxx_ext / "libcxx/include"), "-I", str(cxx_ext / "libcxxabi/include")]
    static_base = [ls_inc, pathlib.Path(res_dir), libcxx_here, cxx_ext / "libcxx/include", cxx_ext / "libcxxabi/include"]

    avail_syms = read_exports(args.repo, args.cxx_out)
    args.out.mkdir(parents=True, exist_ok=True)

    ld_dir = args.ext / "libdispatch"
    ld_srcs, ld_skip = parse_cmake_list(ld_dir / "CMakeLists.txt", "dispatch_SRCS")
    ld_flags = [
        "-Dtypeof=__typeof__", "-DPRIVATE", "-D__PTHREAD_EXPOSE_INTERNALS__", "-D__BLOCKS__",
        "-DDISPATCH_USE_DTRACE=0", "-DNeXT_RUNTIME=1", "-DNS_RETURNS_INNER_POINTER=",
        "-DDISPATCH_USE_INTERNAL_WORKQUEUE=0", "-DDISPATCH_USE_KEVENT_WORKQUEUE=0",
        "-DDISPATCH_USE_KEVENT_WORKLOOP=0", "-DHAVE_PTHREAD_WORKQUEUE_QOS=0",
        "-DVOUCHER_USE_MACH_VOUCHER=0", "-DDISPATCH_USE_WORKQUEUE_NARROWING=0",
        "-DOS_ATOMIC_CONFIG_MEMORY_ORDER_DEPENDENCY=1", "-D__DARWIN_UNIX03",
        "-I", str(ld_dir), "-I", str(ld_dir / "private"), "-I", str(ld_dir / "src"),
    ] + cxx_inc

    ob_dir = args.ext / "objc4"
    ob_all, ob_skip = parse_cmake_list(ob_dir / "runtime/CMakeLists.txt", "objc_SRCS")
    ob_srcs = [f"runtime/{s}" for s in ob_all if not s.endswith(".S") or "arm64" in s or s == "objc-sel-table.S"]
    ob_flags = [
        "-D__STDC_NO_ATOMICS__", "-D__DARWIN_UNIX03", "-fblocks", "-fobjc-legacy-dispatch",
        "-fno-rtti", "-fno-exceptions", "-DOBJC_NO_GC", "-DTARGET_OS_IPHONE=0",
        "-DOS_OBJECT_USE_OBJC=0", "-D_LIBCPP_VISIBLE=", "-std=gnu++14", "-I", str(ob_dir / "runtime"),
    ] + cxx_inc

    cf_dir = args.ext / "corefoundation"
    cf_c, cf_c_skip = parse_cmake_list(cf_dir / "CMakeLists.txt", "cf_c_sources")
    cf_all, cf_all_skip = parse_cmake_list(cf_dir / "CMakeLists.txt", "cf_sources")
    cf_c_set = set(cf_c)
    cf_srcs = [s for s in cf_c + cf_all if s != "NSInvoke-x86.S" and s.endswith((".c", ".m", ".S"))]
    cf_flags = [
        "-fblocks", "-fconstant-cfstrings", "-fexceptions",
        "-include", str(cf_dir / "CoreFoundation_Prefix.h"), "-include", str(cf_dir / "macros.h"),
        "-DCF_BUILDING_CF", "-DDEPLOYMENT_TARGET_MACOSX=1", "-DU_SHOW_DRAFT_API=1",
        "-DU_SHOW_CPLUSPLUS_API=0", "-DINCLUDE_OBJC", "-DDISPATCH_SUPPORT=1",
        "-D__CONSTANT_CFSTRINGS__=1", "-D__CONSTANT_STRINGS__=1", "-DOBJC_OLD_DISPATCH_PROTOTYPES=1",
        "-I", str(cf_dir), "-I", str(cf_dir / "include"),
    ] + cxx_inc

    reports = [
        probe_library("libdispatch", ld_dir, ld_srcs, ld_skip, ld_flags,
                      lambda r: ["-fno-exceptions", "-std=c++11", "-D_Bool=bool"] if r.endswith(".cpp") else [],
                      base_inc, [ld_dir, ld_dir / "private", ld_dir / "src"] + static_base,
                      args.out, avail_syms, sdk_path, args.jobs),
        probe_library("objc4", ob_dir, ob_srcs, ob_skip, ob_flags, lambda r: [],
                      base_inc, [ob_dir / "runtime"] + static_base,
                      args.out, avail_syms, sdk_path, args.jobs),
        probe_library("corefoundation", cf_dir, cf_srcs, cf_c_skip + cf_all_skip, cf_flags,
                      lambda r: ["-x", "objective-c"] if r in cf_c_set else [],
                      base_inc, [cf_dir, cf_dir / "include"] + static_base,
                      args.out, avail_syms, sdk_path, args.jobs),
    ]

    any_leak = False
    for r in reports:
        print(
            f"{r['name']}: sha={r['sha'][:10]} licence={r['licence']} owner_gated={r['owner_gated']} "
            f"sources={r['total_sources']} ok={r['compiled_ok']} fail={r['failed']} "
            f"first_miss_hdrs={r['missing_headers_count']} static_miss_hdrs={r['static_missing_includes_count']} "
            f"dangling_symlinks={r['dangling_symlinks_total']} (include={r['dangling_include_symlinks']}) "
            f"missing_syms={len(r['missing_symbols_from_compiled'])} sdk_leaks={len(r['sdk_leaks'])}"
        )
        if r["sdk_leaks"]:
            any_leak = True
            for lk in r["sdk_leaks"][:10]:
                print(f"  LEAK: {lk}", file=sys.stderr)
        for cat in ("posix_c", "darwin_private", "cross_lib", "other"):
            items = r["static_missing_includes_by_category"][cat]
            if items:
                print(f"  static missing {cat} ({len(items)}): " + ", ".join(f"{it['header']}({it['refs']})" for it in items[:8]))

    report_path = args.out / "report.json"
    report_path.write_text(json.dumps({"available_exports": len(avail_syms), "libraries": reports}, indent=2) + "\n")
    print(f"wrote {report_path}")
    return 3 if any_leak else 0


if __name__ == "__main__":
    raise SystemExit(main())
