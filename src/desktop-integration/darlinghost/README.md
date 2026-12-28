# darlinghost: the host provider for Darling on macOS

Guest programs reach macOS services (windows, audio, video decoding) through one host process, `dh-provider`, and one
small C library, `libdarlinghost`. Control calls are Mach messages. Bulk data will use shared memory.

    guest framework -> libdarlinghost -> Mach messages -> dh-provider -> macOS frameworks

Status: step H0. Connecting, disconnecting, identity checks, limits and teardown work. The other 26 calls check the
connection handle, NULL buffers and the rectangle count, then return `DH_E_UNSUPPORTED`. The ring (H1) and the audio channel (H2) follow.

## Parts

| Path | What it is |
|---|---|
| `include/darlinghost.h` | Public API, the same for every guest arch: 32-bit fields only, at most 8 arguments |
| `include/darlinghost_host.h` | Host-side extra: `dh_host_resolve()`, called by an emulator before its guest starts |
| `include/dh_proto.h` | Wire messages and the schema table (internal) |
| `client/dh_client.c` | The library: a dylib for native arm64 guests, a static archive for emulator hosts |
| `provider/dh_provider.c` | The provider |
| `provider/dh_run.c` | `dh-run`, the interim launcher: starts the provider, checks its identity, runs a guest |
| `provider/dh_bootstrap_raw.c` | Raw bootstrap check-in and lookup, because the host's own calls are refused by machsrv |
| `tools/` | Build scripts and `check_api.py`, which keeps the API within what the emulated-guest bridge can pass |
| `tests/` | `h0.sh` and its programs, `mutate_h0.py`; `ring.sh` and its programs, `mutate_ring.py` |

## Build and test

    tools/build_host.sh ARCH OUTDIR            # dh-provider and dh-run; ARCH: arm64, x86_64 or host
    tools/build_client.sh host ARCH OUTDIR     # libdarlinghost_host.a
    tools/build_client.sh guest OUTDIR         # libdarlinghost.dylib for native arm64 guests
    tests/h0.sh [--host arm64|x86_64] [--quick] [--asan]
    python3 -I tests/mutate_h0.py [--host arm64|x86_64] --jobs 4  # weakens 37 safety checks one at a time and expects a test to fail
    tests/ring.sh  # the shared-memory ring, include/dh_ring.h
    python3 -I tests/mutate_ring.py --jobs 2  # the same for the ring, 83 checks

The native guest cases need an arm64 host, a built private libSystem (`DH_TEST_LIBSYSTEM`) and a guest dyld
(`DH_TEST_DYLD`); see the head of `tests/h0.sh`. Everything else also builds and runs for x86_64 hosts.

    dh-run [--test] [--offscreen] --provider OUTDIR/dh-provider -- /path/to/launch --root R dyld R/app/guest

Programs are started by path; `dh-run` does not search `PATH`.

## Trust

- The launcher checks that the process which registered the service is the provider it started, and hands the provider's
  pidversion to the guest. The client accepts a reply only from that pidversion, so a process that takes the name first
  is refused.
- The provider checks the id, port, size, complex bit and descriptor count of every message, and drops what does not match.
- `--test` uses a separate service name. A `DH_TEST` connection is accepted only from the one driver process the launcher named.
- Limits: 8 connections per process, 64 in total.

Open points are in `known-issues.md`; the origin of the code is in `PROVENANCE.md`.
