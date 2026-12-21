#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Test optional-wrapper acquisition, using a host adapter for Mach-O metadata.

The generated acquisition/availability C is used verbatim; the host library must stay loaded when the wrapper is unloaded (no release). Symbol
resolvers and the Mach-O __elfname section are excluded from the host adapter.
The elf_calls hooks count acquisitions and releases, with a barrier forcing
concurrent lazy acquisitions to overlap. This is a host test, not a Darwin ABI
or symbol-resolver test. Run with --wrapgen, --elf, --source-dir and --out.
"""
import argparse
import os
from pathlib import Path
import shlex
import subprocess

HARNESS = r'''
#define _GNU_SOURCE
#include <elfcalls.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { THREADS = 8, READS = 100 };
static pthread_barrier_t barrier;
static int opened, closed, threaded, missing, bad, expected;
static int (*available)(void);
static void *acquire(const char *name) {
    (void)name;
    __atomic_add_fetch(&opened, 1, __ATOMIC_RELAXED);
    if (__atomic_load_n(&threaded, __ATOMIC_ACQUIRE)) {
        struct timespec req = { 0, 10000000L }, rem = { 0, 0 };
        nanosleep(&req, &rem);
    }
    return missing ? NULL : &opened;
}
static void *resolve_sym(void *handle, const char *name) {
    (void)name;
    return handle == &opened ? (void *)resolve_sym : NULL;
}
static int release_handle(void *handle) {
    if (handle != &opened) abort();
    __atomic_add_fetch(&closed, 1, __ATOMIC_RELAXED);
    return 0;
}
static struct elf_calls hooks = {
    .dlopen = acquire, .dlsym = resolve_sym, .dlopen_fatal = acquire,
    .dlclose_fatal = release_handle
};
struct elf_calls *_elfcalls = &hooks;
static void *reader(void *arg) {
    (void)arg;
    pthread_barrier_wait(&barrier);
    for (int i = 0; i < READS; ++i)
        if (available() != expected)
            __atomic_add_fetch(&bad, 1, __ATOMIC_RELAXED);
    return NULL;
}
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    missing = !strcmp(argv[2], "missing");
    if (!strcmp(argv[2], "no-hook")) hooks.dlopen = NULL;
    if (!strcmp(argv[2], "no-table")) _elfcalls = NULL;
    int should_open = _elfcalls && _elfcalls->dlopen;
    expected = should_open && !missing;
    if (pthread_barrier_init(&barrier, NULL, THREADS)) return 2;
    void *module = dlopen(argv[1], RTLD_NOW);
    if (!module) { fprintf(stderr, "%s\n", dlerror()); return 2; }
    available = dlsym(module, "fixture_available");
    if (!available) return 2;
    if (__atomic_load_n(&opened, __ATOMIC_RELAXED) != 0) {
        fprintf(stderr, "unexpected eager open on module load: opened=%d\n", opened);
        return 1;
    }
    __atomic_store_n(&threaded, 1, __ATOMIC_RELEASE);
    pthread_t threads[THREADS];
    for (int i = 0; i < THREADS; ++i)
        if (pthread_create(&threads[i], NULL, reader, NULL)) _Exit(2);
    for (int i = 0; i < THREADS; ++i)
        if (pthread_join(threads[i], NULL)) return 2;
    if (dlclose(module)) return 2;
    pthread_barrier_destroy(&barrier);
    printf("WRAPPER_ACQUISITIONS=%d RELEASES=%d BAD_READS=%d MODE=%s\n",
           opened, closed, bad, argv[2]);
    return opened == should_open && closed == 0 && bad == 0 ? 0 : 1;
}
'''

def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ['wrapgen','elf','source-dir','out']:
        p.add_argument('--'+key,required=True)
    a = p.parse_args()
    out = Path(a.out).resolve()
    out.mkdir(parents=True,exist_ok=True)
    generated = out/'generated.c'
    subprocess.run([a.wrapgen,a.elf,str(generated),str(out/'vars.h'),'fixture_available'],check=True)
    body = generated.read_text().split('#if defined(__arm64__)',1)[0]
    assert 'dlclose_fatal' not in body, 'wrappers must not unload host libraries'
    assert '__attribute__((constructor))' not in body, 'optional wrappers must open lazily without constructors'
    (out/'adapter.c').write_text(body+'\nconst char __elfname[] = "fixture";\n')
    (out/'harness.c').write_text(HARNESS)
    inc = str(Path(a.source_dir)/'src/startup/mldr/elfcalls')
    cc = shlex.split(os.environ.get('CC', 'clang'))
    statuses = []
    for variant, defs in (('host', []), ('arm64-symbols', ['-D__arm64__=1'])):
        wso = out/f'wrapper-{variant}.so'
        bin_h = out/f'harness-{variant}'
        subprocess.run(cc+defs+['-shared','-fPIC','-I',inc,str(out/'adapter.c'),'-o',str(wso)],check=True)
        subprocess.run(cc+['-pthread','-rdynamic','-I',inc,str(out/'harness.c'),'-ldl','-o',str(bin_h)],check=True)
        for mode in ['present', 'missing', 'no-hook', 'no-table']:
            r = subprocess.run([str(bin_h),str(wso),mode],capture_output=True,text=True,timeout=20)
            print(r.stdout,end='')
            if r.returncode:
                print(r.stderr, end='')
            print(f'WRAPPER_VARIANT={variant} WRAPPER_MODE={mode} RC={r.returncode}')
            statuses.append(r.returncode)
    return 0 if all(status == 0 for status in statuses) else 1

if __name__ == '__main__':
    raise SystemExit(main())
