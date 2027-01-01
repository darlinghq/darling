# darlinghost: the host provider for Darling on macOS

Guest programs reach macOS services (windows, audio, video decoding) through one host process, `dh-provider`, and one
small C library, `libdarlinghost`. Control calls are Mach messages. Bulk data will use shared memory.

    guest framework -> libdarlinghost -> Mach messages -> dh-provider -> macOS frameworks

Status: Connecting, disconnecting, identity checks, limits and teardown work. The other 26 calls check the
connection handle, NULL buffers and the rectangle count, then return `DH_E_UNSUPPORTED`. The channel layer and the ring are in place, but no kind of
channel uses them yet; shared regions (H1) and the audio channel (H2) follow.

## Parts

| Path | What it is |
|---|---|
| `include/darlinghost.h` | Public API, the same for every guest arch: 32-bit fields only, at most 8 arguments |
| `include/darlinghost_host.h` | Host-side extra: `dh_host_resolve()`, called by an emulator before its guest starts |
| `include/dh_proto.h` | Wire messages and the schema table (internal) |
| `client/dh_client.c` | The library: a dylib for native arm64 guests, a static archive for emulator hosts |
| `client/dh_client_call.h` | One request with its reply, for the client file of each kind of channel (internal) |
| `provider/dh_provider.c` | The provider: connections, identity, teardown |
| `provider/dh_channel.h` | What a kind of channel (window, audio, video) implements, and what it may call |
| `provider/dh_channel.c` | The core side of it: handles, dispatch, limits, replies |
| `provider/dh_regport.h` | The registered-port handover from dh-run to the provider (internal) |
| `provider/dh_run.c` | `dh-run`, the interim launcher: starts the provider, checks its identity, runs a guest |
| `provider/dh_bootstrap_raw.c` | Raw bootstrap check-in and lookup, because the host's own calls are refused by machsrv |
| `tools/` | Build scripts and `check_api.py`, which keeps the API within what the emulated-guest bridge can pass |
| `include/dh_ring.h` | The shared-memory ring between a guest and the provider (internal) |
| `tests/` | `h0.sh`, `mutate_h0.py`; `ring.sh`, `mutate_ring.py`; `channel.sh`, with a kind of channel made for the tests; and their programs |

## Build and test

    tools/build_host.sh ARCH OUTDIR            # dh-provider and dh-run; ARCH: arm64, x86_64 or host
    tools/build_client.sh host ARCH OUTDIR     # libdarlinghost_host.a
    tools/build_client.sh guest OUTDIR         # libdarlinghost.dylib for native arm64 guests
    tests/h0.sh [--host arm64|x86_64] [--quick] [--asan]
    python3 -I tests/mutate_h0.py [--host arm64|x86_64] --jobs 4  # weakens 37 safety checks one at a time and expects a test to fail
    tests/ring.sh  # the shared-memory ring, include/dh_ring.h
    python3 -I tests/mutate_ring.py --jobs 2  # the same for the ring, 84 checks
    tests/shared.sh  # dh_shared.h: every alignment, and the object code has no paired, vector or atomic access
    tests/region.sh  # regions, doorbells and the client mapping
    tests/cache_live.sh  # a second process changes the cache mode while the ring runs; two planted defects must die of a signal
    python3 -I tests/mutate_shared.py .  # 13 planted defects in dh_shared.h against shared.sh (no-barrier stays green: nothing can see it)
    tests/mutate_region.sh  # weakens region, doorbell and target checks one at a time (23); each must turn a case red
    tests/channel.sh [--host arm64|x86_64] [--quick] [--asan|--tsan]  # the channel layer

The native guest cases need an arm64 host, a built private libSystem (`DH_TEST_LIBSYSTEM`) and a guest dyld
(`DH_TEST_DYLD`); see the head of `tests/h0.sh`. Everything else also builds and runs for x86_64 hosts.

    dh-run [--test] [--offscreen] --provider OUTDIR/dh-provider -- /path/to/launch --root R dyld R/app/guest

Programs are started by path; `dh-run` does not search `PATH`.

## Trust

- The launcher checks that the process which registered the service is the provider it started, and hands the provider's
  pidversion to the guest. The client accepts a reply only from that pidversion, so a process that takes the name first
  is refused.
- The provider checks the id, port, size, complex bit and descriptor count of every message, and drops what does not match; a message that does not match on a connection port also ends that connection.
- `--test` uses a separate service name. A `DH_TEST` connection is accepted only from the one driver process the launcher named.
- A connection ends when its client disconnects, drops its ports, exits or execs. The provider refuses rights to its own ports,
  which could otherwise keep a connection alive after its client.
- Limits: 8 connections per process, 64 in total; 32 channels per connection, 256 in total; 512 MiB of shared memory per
  connection and the smaller of 4 GiB and a quarter of the RAM in total. A channel counts until its shutdown has finished. The totals are shared, so one guest can use them up.

Open points are in `known-issues.md`; the origin of the code is in `PROVENANCE.md`.
